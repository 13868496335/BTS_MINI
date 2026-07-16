#include "serial/SerialDebugWidget.h"

#include "serial/SerialStorageWorker.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace {
QString bytesToHexText(const QByteArray &data)
{
    return QString::fromLatin1(data.toHex(' ').toUpper());
}

QByteArray parseHexText(const QString &text, bool *ok)
{
    QString compact = text;
    compact.remove(QRegularExpression(QStringLiteral("\\s")));

    if (compact.isEmpty() || compact.size() % 2 != 0
        || compact.contains(QRegularExpression(QStringLiteral("[^0-9a-fA-F]")))) {
        *ok = false;
        return {};
    }

    *ok = true;
    return QByteArray::fromHex(compact.toLatin1());
}
}

SerialDebugWidget::SerialDebugWidget(QWidget *parent)
    : QWidget(parent)
    , m_serialPort(new QSerialPort(this))
    , m_autoSendTimer(new QTimer(this))
    , m_storageWorker(new SerialStorageWorker(m_packetQueue, this))
{
    setupUi();
    refreshPorts();
    loadConfigToUi();

    SerialStorageWorker::initializeTable();
    for (const SerialPacket &packet : SerialStorageWorker::loadRecentPackets()) {
        appendLog(packet.direction, packet.payload);
    }

    connect(m_serialPort, &QSerialPort::readyRead, this, &SerialDebugWidget::handleReadyRead);
    connect(m_autoSendTimer, &QTimer::timeout, this, &SerialDebugWidget::sendData);

    // 入库线程独立轮询队列：UI 收到数据只入队，SQLite 写入在后台单线程处理。
    m_storageWorker->start();
}

SerialDebugWidget::~SerialDebugWidget()
{
    saveCurrentConfig();
    if (m_autoSendTimer->isActive()) {
        m_autoSendTimer->stop();
    }
    if (m_serialPort->isOpen()) {
        m_serialPort->close();
    }
    m_storageWorker->stop();
    m_storageWorker->wait(1500);
}

void SerialDebugWidget::setupUi()
{
    auto *rootLayout = new QVBoxLayout(this);

    auto *configGroup = new QGroupBox(QStringLiteral("串口配置"), this);
    auto *configLayout = new QGridLayout(configGroup);

    m_portCombo = new QComboBox(configGroup);
    m_baudCombo = new QComboBox(configGroup);
    m_refreshButton = new QPushButton(QStringLiteral("刷新"), configGroup);
    m_openButton = new QPushButton(QStringLiteral("打开串口"), configGroup);
    m_virtualTestButton = new QPushButton(QStringLiteral("虚拟测试"), configGroup);
    m_hexDisplayCheck = new QCheckBox(QStringLiteral("HEX显示"), configGroup);

    const QList<int> baudRates{9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600};
    for (int baudRate : baudRates) {
        m_baudCombo->addItem(QString::number(baudRate), baudRate);
    }

    configLayout->addWidget(new QLabel(QStringLiteral("串口"), configGroup), 0, 0);
    configLayout->addWidget(m_portCombo, 0, 1);
    configLayout->addWidget(m_refreshButton, 0, 2);
    configLayout->addWidget(new QLabel(QStringLiteral("波特率"), configGroup), 0, 3);
    configLayout->addWidget(m_baudCombo, 0, 4);
    configLayout->addWidget(m_hexDisplayCheck, 0, 5);
    configLayout->addWidget(m_openButton, 0, 6);
    configLayout->addWidget(m_virtualTestButton, 0, 7);
    //某一列在窗口变宽时分配多少“额外空间”,串口下拉框 : 波特率下拉框 = 2 : 1
    configLayout->setColumnStretch(1, 2);
    configLayout->setColumnStretch(4, 1);

    auto *sendGroup = new QGroupBox(QStringLiteral("发送数据"), this);
    auto *sendLayout = new QGridLayout(sendGroup);
    m_sendEdit = new QTextEdit(sendGroup);
    m_sendEdit->setPlaceholderText(QStringLiteral("输入要发送的数据；HEX发送时示例：01 03 00 00 00 02"));
    m_sendEdit->setFixedHeight(92);

    m_sendButton = new QPushButton(QStringLiteral("发送"), sendGroup);
    m_sendHexCheck = new QCheckBox(QStringLiteral("HEX发送"), sendGroup);
    m_autoSendCheck = new QCheckBox(QStringLiteral("自动发送"), sendGroup);
    m_autoSendIntervalSpin = new QSpinBox(sendGroup);
    m_autoSendIntervalSpin->setRange(100, 60000);
    m_autoSendIntervalSpin->setSingleStep(100);
    m_autoSendIntervalSpin->setSuffix(QStringLiteral(" ms"));

    sendLayout->addWidget(m_sendEdit, 0, 0, 1, 6);
    sendLayout->addWidget(m_sendButton, 1, 0);
    sendLayout->addWidget(m_sendHexCheck, 1, 1);
    sendLayout->addWidget(m_autoSendCheck, 1, 2);
    sendLayout->addWidget(new QLabel(QStringLiteral("间隔"), sendGroup), 1, 3);
    sendLayout->addWidget(m_autoSendIntervalSpin, 1, 4);
    sendLayout->setColumnStretch(5, 1);

    auto *logGroup = new QGroupBox(QStringLiteral("日志窗口"), this);
    auto *logLayout = new QVBoxLayout(logGroup);
    m_logEdit = new QTextEdit(logGroup);
    m_logEdit->setReadOnly(true);
    m_clearLogButton = new QPushButton(QStringLiteral("清空显示"), logGroup);
    auto *logButtonLayout = new QHBoxLayout;
    logButtonLayout->addStretch();//弹簧/伸缩因子，让【清空显示】按钮靠右；占满剩余空间，把后面的按钮挤到右边
    logButtonLayout->addWidget(m_clearLogButton);
    logLayout->addWidget(m_logEdit);
    logLayout->addLayout(logButtonLayout);

    rootLayout->addWidget(configGroup);
    rootLayout->addWidget(sendGroup);
    rootLayout->addWidget(logGroup, 1);//第二个参数(1)：吃掉剩下的高度,configGroup和sendGroup固定按自己需要的高度


    connect(m_refreshButton, &QPushButton::clicked, this, &SerialDebugWidget::refreshPorts);
    connect(m_openButton, &QPushButton::clicked, this, &SerialDebugWidget::toggleSerialPort);
    connect(m_sendButton, &QPushButton::clicked, this, &SerialDebugWidget::sendData);
    connect(m_virtualTestButton, &QPushButton::clicked, this, &SerialDebugWidget::handleVirtualTest);
    connect(m_clearLogButton, &QPushButton::clicked, m_logEdit, &QTextEdit::clear);

    connect(m_portCombo, &QComboBox::currentTextChanged, this, &SerialDebugWidget::saveCurrentConfig);
    connect(m_baudCombo, &QComboBox::currentTextChanged, this, &SerialDebugWidget::saveCurrentConfig);
    connect(m_hexDisplayCheck, &QCheckBox::toggled, this, &SerialDebugWidget::saveCurrentConfig);
    connect(m_sendHexCheck, &QCheckBox::toggled, this, &SerialDebugWidget::saveCurrentConfig);
    connect(m_autoSendCheck, &QCheckBox::toggled, this, &SerialDebugWidget::updateAutoSendTimer);
    connect(
        m_autoSendIntervalSpin, // 发送信号的对象：自动发送间隔输入框
        qOverload<int>(&QSpinBox::valueChanged),  // 当数值发生变化时，触发 实参是int 版本的 valueChanged 信号
        this,      // 接收对象：当前 SerialDebugWidget
        &SerialDebugWidget::updateAutoSendTimer         // 执行槽函数：更新自动发送定时器
        );
}

void SerialDebugWidget::loadConfigToUi()
{
    const SerialPortConfig config = SerialConfigManager::load();
    const QSignalBlocker portBlocker(m_portCombo);
    const QSignalBlocker baudBlocker(m_baudCombo);
    const QSignalBlocker hexDisplayBlocker(m_hexDisplayCheck);
    const QSignalBlocker sendHexBlocker(m_sendHexCheck);
    const QSignalBlocker autoSendBlocker(m_autoSendCheck);
    const QSignalBlocker intervalBlocker(m_autoSendIntervalSpin);

    const int portIndex = m_portCombo->findText(config.portName);
    if (portIndex >= 0) {
        m_portCombo->setCurrentIndex(portIndex);
    } else if (!config.portName.isEmpty()) {
        m_portCombo->addItem(config.portName);
        m_portCombo->setCurrentText(config.portName);
    }

    const int baudIndex = m_baudCombo->findData(config.baudRate);
    if (baudIndex >= 0) {
        m_baudCombo->setCurrentIndex(baudIndex);
    }

    m_hexDisplayCheck->setChecked(config.hexDisplay);
    m_sendHexCheck->setChecked(config.sendAsHex);
    m_autoSendCheck->setChecked(config.autoSend);
    m_autoSendIntervalSpin->setValue(config.autoSendIntervalMs);

    updateAutoSendTimer();
}

void SerialDebugWidget::refreshPorts()
{
    const QString selectedPort = m_portCombo->currentText();

    // 临时阻止 m_portCombo 发出信号。
    // 因为 clear()、addItem()、setCurrentIndex() 都可能触发 currentTextChanged 信号。
    // 你的 currentTextChanged 又连接了 saveCurrentConfig()，
    // 如果不屏蔽信号，刷新串口列表时可能会把空串口/中间状态错误保存到 cfg.json。
    // blocker 是局部对象，创建时开始阻塞信号，函数结束自动恢复信号。

    // QSignalBlocker 是 RAII 写法：
    // 创建 blocker 时，开始 blockSignals(true)；
    // 函数结束 blocker 析构时，自动恢复原来的信号状态。
    const QSignalBlocker blocker(m_portCombo);
    m_portCombo->clear();

    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        m_portCombo->addItem(info.portName());
    }

    const int index = m_portCombo->findText(selectedPort);
    if (index >= 0) {
        m_portCombo->setCurrentIndex(index);
    }
}

void SerialDebugWidget::toggleSerialPort()
{
    if (m_serialPort->isOpen()) {
        m_serialPort->close();
        //"SYS" 是 C 风格字符串：const char*,Qt 还要临时转换成 QString;如果是QStringLiteral("SYS")，编译期就准备好 QString 字符串，运行时少一次转换
        m_openButton->setText(QStringLiteral("打开串口"));
        appendLog("SYS", QStringLiteral("串口已关闭").toUtf8());
        return;
    }

    if (!hasValidSerialConfig()) {
        QMessageBox::warning(this, QStringLiteral("串口配置"), QStringLiteral("请选择串口并设置正确的波特率"));
        return;
    }

    const SerialPortConfig config = currentConfig();
    m_serialPort->setPortName(config.portName);
    m_serialPort->setBaudRate(config.baudRate);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::OneStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serialPort->open(QIODevice::ReadWrite)) {
        QMessageBox::critical(this, QStringLiteral("打开失败"), m_serialPort->errorString());
        return;
    }

    saveCurrentConfig();
    m_openButton->setText(QStringLiteral("关闭串口"));
    appendLog(QStringLiteral("SYS"), QStringLiteral("串口已打开").toUtf8());
}

void SerialDebugWidget::sendData()
{
    bool ok = false;
    const QByteArray payload = buildSendPayload(&ok);
    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("发送失败"), QStringLiteral("HEX格式不正确"));
        updateAutoSendTimer();
        return;
    }

    if (payload.isEmpty()) {
        return;
    }

    if (!m_serialPort->isOpen()) {
        QMessageBox::warning(this, QStringLiteral("发送失败"), QStringLiteral("请先打开串口"));
        updateAutoSendTimer();
        return;
    }

    const qint64 written = m_serialPort->write(payload);
    if (written < 0) {
        QMessageBox::warning(this, QStringLiteral("发送失败"), m_serialPort->errorString());
        return;
    }

    appendLog(QStringLiteral("TX"), payload);
    enqueuePacket(QStringLiteral("TX"), payload);
    saveCurrentConfig();
}

void SerialDebugWidget::handleReadyRead()
{
    const QByteArray data = m_serialPort->readAll();
    if (data.isEmpty()) {
        return;
    }

    appendLog(QStringLiteral("RX"), data);
    enqueuePacket(QStringLiteral("RX"), data);
}

void SerialDebugWidget::handleVirtualTest()
{
    if (!hasValidSerialConfig()) {
        QMessageBox::warning(this, QStringLiteral("虚拟测试"), QStringLiteral("串口或波特率配置不正确，请先选择配置"));
        return;
    }

    const QByteArray payload = QByteArrayLiteral("VIRTUAL_TEST,VALUE=123.45,OK=1");
    appendLog(QStringLiteral("VIRTUAL-RX"), payload);
    enqueuePacket(QStringLiteral("VIRTUAL-RX"), payload);
    saveCurrentConfig();
}

void SerialDebugWidget::saveCurrentConfig()
{
    SerialConfigManager::save(currentConfig());
}

void SerialDebugWidget::updateAutoSendTimer()
{
    saveCurrentConfig();

    if (m_autoSendCheck->isChecked()) {
        m_autoSendTimer->start(m_autoSendIntervalSpin->value());
    } else {
        m_autoSendTimer->stop();
    }
}

SerialPortConfig SerialDebugWidget::currentConfig() const
{
    SerialPortConfig config;
    config.portName = m_portCombo->currentText();
    config.baudRate = m_baudCombo->currentData().toInt();
    config.hexDisplay = m_hexDisplayCheck->isChecked();
    config.sendAsHex = m_sendHexCheck->isChecked();
    config.autoSend = m_autoSendCheck->isChecked();
    config.autoSendIntervalMs = m_autoSendIntervalSpin->value();
    return config;
}

void SerialDebugWidget::appendLog(const QString &direction, const QByteArray &data)
{
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
    m_logEdit->append(QStringLiteral("[%1] [%2] %3").arg(timestamp, direction, formatPayload(data)));
}

void SerialDebugWidget::enqueuePacket(const QString &direction, const QByteArray &data)
{
    SerialPacket packet;
    packet.direction = direction;
    packet.payload = data;
    packet.timestamp = QDateTime::currentDateTime();
    m_packetQueue.enqueue(packet);
}

QByteArray SerialDebugWidget::buildSendPayload(bool *ok) const
{
    if (m_sendHexCheck->isChecked()) {
        return parseHexText(m_sendEdit->toPlainText(), ok);
    }

    *ok = true;
    return m_sendEdit->toPlainText().toUtf8();
}

QString SerialDebugWidget::formatPayload(const QByteArray &data) const
{
    if (m_hexDisplayCheck->isChecked()) {
        return bytesToHexText(data);
    }

    return QString::fromUtf8(data);
}

bool SerialDebugWidget::hasValidSerialConfig() const
{
    return !m_portCombo->currentText().trimmed().isEmpty()
        && m_baudCombo->currentData().toInt() > 0;
}
