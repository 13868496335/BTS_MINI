#include "ui/MainWindow.h"

#include "acquisition/AcquisitionService.h"
#include "network/DeviceClient.h"
#include "network/VirtualDeviceServer.h"
#include "storage/DatabaseManager.h"
#include "ui/ChannelCard.h"
#include "ui/ChannelDataWindow.h"
#include "ui/ChannelInfoDialog.h"
#include "ui/LogDialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QRubberBand>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QtMath>

#include <utility>

//匿名命名空间(文件级别的private（命名空间内的函数和变量不用在头文件中定义）,当前cpp内随便访问命名空间内的函数和变量；可以和别的文件中的变量重名)
namespace {
// 树节点自定义数据角色
constexpr int TypeRole = Qt::UserRole + 1;      // 节点类型：服务器/设备/单元  //constexpr:在编译期间就能确定,const的升级版
constexpr int IdRole = Qt::UserRole + 2;        // 服务器ID //Qt::UserRole 就是一个"安全起始线"，你从这个线往后自定角色，怎么都不会踩到 Qt 的脚
constexpr int DeviceIdRole = Qt::UserRole + 3;  // 设备ID

// 生成通道卡片的唯一键：设备ID:单元序号:通道序号
QString cardKey(const QString &deviceId, int unitIndex, int channelIndex)
{
    return QStringLiteral("%1:%2:%3").arg(deviceId).arg(unitIndex).arg(channelIndex);
}
}

// ----------------------------------------------------------------------------
// 构造函数：初始化各个服务、UI 和信号槽连接
MainWindow::MainWindow(DatabaseManager &database, QWidget *parent)
    : QMainWindow(parent)
    , m_database(database)
    , m_colorPolicy(database.loadColorPolicy())
    , m_server(new VirtualDeviceServer(this))
    , m_client(new DeviceClient(this))
    , m_acquisition(new AcquisitionService(database, this))
    , m_tpsTimer(new QTimer(this))
    , m_uiFlushTimer(new QTimer(this))
{
    setupUi();            // 搭建主界面
    loadDeviceTree();     // 加载左侧设备树
    m_acquisition->start();// 启动数据采集服务

    // 设备客户端连接成功 → 更新数据库在线状态、界面状态、记录日志
    connect(m_client, &DeviceClient::connected, this, [this] {
        m_database.setDeviceOnline(m_currentDevice.deviceId, true);
        updateCommsStatus(true);
        updateCurrentDeviceTreeState(true);
        appendLog(tr("%1 设备通讯已连接").arg(m_currentDevice.deviceId));
    });
    // 设备客户端断开连接 → 更新状态为离线
    connect(m_client, &DeviceClient::disconnected, this, [this] {
        if (!m_currentDevice.deviceId.isEmpty()) m_database.setDeviceOnline(m_currentDevice.deviceId, false);
        updateCommsStatus(false);
        updateCurrentDeviceTreeState(false);
        appendLog(tr("设备通讯已断开"));
    });
    // 连接错误 → 弹出警告，记录日志
    connect(m_client, &DeviceClient::errorOccurred, this, [this](const QString &message) {
        QMessageBox::warning(this, tr("连接失败"), tr("%1\n请检查【虚拟调试】里的服务端是否启动，IP/端口是否一致。").arg(message));
        appendLog(message);
    });
    // 收到批量采样数据 → 推入采集服务队列（队列连接，保证跨线程安全）
    connect(m_client, &DeviceClient::sampleBatchReceived, m_acquisition, &AcquisitionService::enqueueBatch, Qt::QueuedConnection);
    // 采集服务解析出单通道更新 → 刷新界面卡片
    connect(m_acquisition, &AcquisitionService::channelUpdated, this, &MainWindow::handleSample, Qt::QueuedConnection);
    // 虚拟设备服务器的日志消息 → 状态栏日志
    connect(m_server, &VirtualDeviceServer::logMessage, this, &MainWindow::appendLog);
    // 每秒刷新一次数据库写入/查询 TPS 显示
    connect(m_tpsTimer, &QTimer::timeout, this, [this] {
        m_insertTpsLabel->setText(tr("MySQL写入 %1/s").arg(m_database.takeInsertCount()));
        m_queryTpsLabel->setText(tr("MySQL查询 %1/s").arg(m_database.takeQueryCount()));
    });
    m_tpsTimer->start(1000);
    // 定时将缓存的采样数据刷新到界面（每100ms）
    connect(m_uiFlushTimer, &QTimer::timeout, this, &MainWindow::flushPendingSamples);
    m_uiFlushTimer->start(100);
}

// 析构函数：停止采集线程并等待其结束
MainWindow::~MainWindow()
{
    m_acquisition->stop();
    m_acquisition->wait(1500);
}

// ----------------------------------------------------------------------------
// 事件过滤器：处理通道卡片双击打开详情、鼠标拖拽框选、右键清空选择等
bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // 双击底部日志标签 → 打开日志对话框
    if (watched == m_logLabel && event->type() == QEvent::MouseButtonDblClick) {
        LogDialog dialog(m_database, this);
        dialog.exec();
        return true;
    }

    // 通道卡片事件
    if (auto *cardWidget = qobject_cast<ChannelCard *>(watched)) {
        // 双击卡片 → 打开通道综合信息对话框
        if (event->type() == QEvent::MouseButtonDblClick) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton) {
                openChannelInfo(cardWidget->info(), cardWidget->latestSample());
                return true;
            }
        }
        // 左键按下 → 开始画框选择（坐标转换到通道面板）
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton) {
                beginRubberBand(cardWidget->mapTo(m_channelPanel, mouse->pos()));
                return true;
            }
            return false;
        }
        // 鼠标移动且按下左键 → 更新框选矩形
        if (event->type() == QEvent::MouseMove && (static_cast<QMouseEvent *>(event)->buttons() & Qt::LeftButton)) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            updateRubberBand(cardWidget->mapTo(m_channelPanel, mouse->pos()));
            return true;
        }
        // 左键释放 → 完成框选（或切换卡片选中状态）
        if (event->type() == QEvent::MouseButtonRelease) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton) {
                finishRubberBand(cardWidget->mapTo(m_channelPanel, mouse->pos()), cardWidget, mouse->modifiers());
                return true;
            }
        }
    }

    // 通道面板空白区域事件
    if (watched == m_channelPanel) {
        // 右键按下 → 清空所有选择
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::RightButton) {
                clearSelection();
                return true;
            }
            if (mouse->button() == Qt::LeftButton) {
                beginRubberBand(mouse->pos());
                return true;
            }
        }
        if (event->type() == QEvent::MouseMove && (static_cast<QMouseEvent *>(event)->buttons() & Qt::LeftButton)) {
            updateRubberBand(static_cast<QMouseEvent *>(event)->pos());
            return true;
        }
        if (event->type() == QEvent::MouseButtonRelease) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton) {
                finishRubberBand(mouse->pos(), nullptr, mouse->modifiers());
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

// ----------------------------------------------------------------------------
// 搭建主窗口 UI（顶部导航栏、页面堆栈、底部状态栏）
void MainWindow::setupUi()
{
    setWindowTitle(tr("BTS 工业电芯测试上位机"));
    resize(1600, 900);

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 顶部导航栏
    auto *nav = new QWidget(central);
    nav->setObjectName(QStringLiteral("nav"));
    auto *navLayout = new QHBoxLayout(nav);
    navLayout->setContentsMargins(14, 6, 14, 6);
    auto *brand = new QLabel(tr("BCTS"), nav);
    brand->setStyleSheet(QStringLiteral("font-size:28px;font-weight:800;color:#2563eb;"));
    navLayout->addWidget(brand);

    const QStringList pages{tr("首页"), tr("虚拟调试"), tr("流程管理"), tr("数据中心"), tr("设备管理"), tr("系统设置"), tr("导出管理")};
    for (int i = 0; i < pages.size(); ++i) {
        auto *button = new QToolButton(nav);
        button->setText(pages.at(i));
        button->setCheckable(true);
        button->setAutoExclusive(true);
        if (i == 0) button->setChecked(true); // 默认选中首页
        navLayout->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, i] {
            m_rootStack->setCurrentIndex(i);
            if (i == 5) openColorConfig(); // 系统设置页直接打开颜色配置
        });
    }
    navLayout->addStretch();
    navLayout->addWidget(new QLabel(tr("搜索..."), nav));
    root->addWidget(nav);

    // 页面堆栈（切换导航页）
    m_rootStack = new QStackedWidget(central);
    m_rootStack->addWidget(createHomePage());       // 首页（设备树+通道卡片）
    m_rootStack->addWidget(createDebugPage());      // 虚拟调试页
    m_rootStack->addWidget(createPlaceholderPage(tr("流程管理")));
    m_rootStack->addWidget(createPlaceholderPage(tr("数据中心")));
    m_rootStack->addWidget(createPlaceholderPage(tr("设备管理")));
    m_rootStack->addWidget(createPlaceholderPage(tr("系统设置")));
    m_rootStack->addWidget(createPlaceholderPage(tr("导出管理")));
    root->addWidget(m_rootStack, 1);

    // 底部状态栏：日志、TPS、通讯状态
    auto *status = new QWidget(central);
    auto *statusLayout = new QHBoxLayout(status);
    statusLayout->setContentsMargins(14, 3, 14, 3);
    m_logLabel = new QLabel(tr("系统就绪"), status);
    m_insertTpsLabel = new QLabel(tr("MySQL写入 0/s"), status);
    m_queryTpsLabel = new QLabel(tr("MySQL查询 0/s"), status);
    m_commLabel = new QLabel(tr("● 通讯离线"), status);
    m_commLabel->setStyleSheet(QStringLiteral("color:#ef4444;font-weight:600;"));
    statusLayout->addWidget(m_logLabel, 1);
    statusLayout->addWidget(m_insertTpsLabel);
    statusLayout->addWidget(m_queryTpsLabel);
    statusLayout->addWidget(m_commLabel);
    root->addWidget(status);
    m_logLabel->installEventFilter(this); // 双击打开日志对话框

    setCentralWidget(central);
    setStyleSheet(QStringLiteral(
        "QWidget#nav{background:#ffffff;border-bottom:1px solid #dbe3ef;}"
        "QToolButton{padding:9px 18px;border:0;color:#1f2937;background:transparent;}"
        "QToolButton:checked{color:#1683ff;border-bottom:2px solid #1683ff;}"
        "QTreeWidget{background:#f3f6fa;border:0;border-right:1px solid #dbe3ef;font-size:12px;}"
        "QPushButton{padding:5px 12px;}"));
}

// 创建首页：左侧设备树 + 右侧通道网格
QWidget *MainWindow::createHomePage()
{
    auto *page = new QWidget(this);
    auto *splitter = new QSplitter(page);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(splitter);

    // 左侧区域
    auto *left = new QWidget(splitter);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(0);
    m_treeToolbar = new QWidget(left);
    m_treeToolbar->setContextMenuPolicy(Qt::CustomContextMenu);
    auto *toolLayout = new QHBoxLayout(m_treeToolbar);
    toolLayout->setContentsMargins(6, 8, 6, 6);
    auto *search = new QLineEdit(m_treeToolbar);
    search->setPlaceholderText(tr("搜索..."));
    auto *addButton = new QPushButton(QStringLiteral("+"), m_treeToolbar);
    toolLayout->addWidget(search);
    toolLayout->addWidget(addButton);
    leftLayout->addWidget(m_treeToolbar);
    m_deviceTree = new QTreeWidget(left);
    m_deviceTree->setHeaderHidden(true);
    m_deviceTree->setContextMenuPolicy(Qt::CustomContextMenu);
    leftLayout->addWidget(m_deviceTree, 1);
    splitter->addWidget(left);

    // 右侧区域：工具栏 + 通道卡片滚动区域
    auto *right = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(14, 8, 14, 8);
    rightLayout->setSpacing(8);
    auto *toolbar = new QHBoxLayout;
    m_startButton = new QPushButton(tr("启动"), right);
    toolbar->addWidget(m_startButton);
    toolbar->addWidget(new QPushButton(tr("扫描条码"), right));
    toolbar->addStretch();
    toolbar->addWidget(new QLabel(tr("状态筛选"), right));
    rightLayout->addLayout(toolbar);
    connect(m_startButton, &QPushButton::clicked, this, &MainWindow::startSelectedChannels);

    auto *scroll = new QScrollArea(right);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_channelPanel = new QWidget(scroll);
    m_channelPanel->installEventFilter(this); // 用于框选与右键清空
    m_channelLayout = new QVBoxLayout(m_channelPanel);
    m_channelLayout->setContentsMargins(0, 0, 0, 0);
    m_channelLayout->setSpacing(12);
    m_emptyHomeLabel = new QLabel(tr("请在左侧新建服务器和设备，然后点击设备查看通道。"), m_channelPanel);
    m_emptyHomeLabel->setAlignment(Qt::AlignCenter);
    m_channelLayout->addWidget(m_emptyHomeLabel, 1);
    scroll->setWidget(m_channelPanel);
    rightLayout->addWidget(scroll, 1);
    splitter->addWidget(right);
    splitter->setSizes({210, 1320});

    // 右键菜单：新建服务器/设备
    auto showCreateMenu = [this](const QPoint &globalPos, qint64 serverId = 0) {
        QMenu menu(this);
        menu.addAction(tr("新建服务器"), this, [this] { qint64 id = 0; if (createServerDialog(&id)) loadDeviceTree(); });
        menu.addAction(tr("新建设备"), this, [this, serverId] { if (createDeviceDialog(serverId)) loadDeviceTree(); });
        menu.exec(globalPos);
    };
    connect(addButton, &QPushButton::clicked, this, [=] { showCreateMenu(addButton->mapToGlobal(QPoint(0, addButton->height()))); });
    connect(m_treeToolbar, &QWidget::customContextMenuRequested, this, [=](const QPoint &pos) { showCreateMenu(m_treeToolbar->mapToGlobal(pos)); });
    // 设备树节点右键菜单
    connect(m_deviceTree, &QTreeWidget::customContextMenuRequested, this, [=](const QPoint &pos) {
        QTreeWidgetItem *item = m_deviceTree->itemAt(pos);
        if (item) m_deviceTree->setCurrentItem(item);
        QMenu menu(this);
        if (item && item->data(0, TypeRole).toInt() == ServerNode) {
            const qint64 serverId = item->data(0, IdRole).toLongLong();
            menu.addAction(tr("新建设备"), this, [this, serverId] { if (createDeviceDialog(serverId)) loadDeviceTree(); });
        } else if (item && item->data(0, TypeRole).toInt() == DeviceNode) {
            menu.addAction(tr("连接设备"), this, &MainWindow::connectSelectedDevice);
        }
        menu.addAction(tr("新建服务器"), this, [this] { qint64 id = 0; if (createServerDialog(&id)) loadDeviceTree(); });
        menu.exec(m_deviceTree->viewport()->mapToGlobal(pos));
    });
    // 点击设备节点 → 加载该设备的通道面板
    connect(m_deviceTree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        if (item->data(0, TypeRole).toInt() == DeviceNode) loadChannelPanel(deviceFromItem(item));
    });
    return page;
}

// 创建虚拟调试页面：配置服务端端口、采集频率等
QWidget *MainWindow::createDebugPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 22, 28, 22);
    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("服务端口"), page));
    m_portSpin = new QSpinBox(page);
    m_portSpin->setRange(1000, 65535);
    m_portSpin->setValue(m_database.config().virtualServer.port);
    row->addWidget(m_portSpin);
    m_serverButton = new QPushButton(tr("启动服务"), page);
    row->addWidget(m_serverButton);
    row->addSpacing(24);
    row->addWidget(new QLabel(tr("采集频率"), page));
    m_frequencySpin = new QSpinBox(page);
    m_frequencySpin->setRange(20, 10000);
    m_frequencySpin->setSuffix(QStringLiteral(" ms"));
    m_frequencySpin->setValue(m_database.config().virtualServer.sampleIntervalMs);
    row->addWidget(m_frequencySpin);
    m_samplingButton = new QPushButton(tr("采集频率开关"), page);
    m_samplingButton->setCheckable(true);
    row->addWidget(m_samplingButton);
    row->addStretch();
    layout->addLayout(row);
    layout->addWidget(new QLabel(tr("开启后，虚拟服务端按单元推送通道数据；频率越小，上位机收到的数据越密。"), page));
    layout->addStretch();

    // 启动/停止虚拟服务
    connect(m_serverButton, &QPushButton::clicked, this, [this] {
        if (m_server->isRunning()) {
            m_server->stop();
            m_serverButton->setText(tr("启动服务"));
        } else if (m_server->start(static_cast<quint16>(m_portSpin->value()))) {
            m_serverButton->setText(tr("停止服务"));
        }
    });
    // 采集间隔修改
    connect(m_frequencySpin, qOverload<int>(&QSpinBox::valueChanged), m_server, &VirtualDeviceServer::setSampleInterval);
    // 采集开关切换
    connect(m_samplingButton, &QPushButton::toggled, this, [this](bool checked) {
        m_server->setSampleInterval(m_frequencySpin->value());
        m_server->setSamplingEnabled(checked);
        m_samplingButton->setText(checked ? tr("停止采集") : tr("采集频率开关"));
    });
    return page;
}

// 创建占位页面（其他功能暂未实现）
QWidget *MainWindow::createPlaceholderPage(const QString &title)
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    auto *label = new QLabel(title + tr(" 内容区"), page);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(QStringLiteral("font-size:22px;color:#64748b;"));
    layout->addWidget(label);
    return page;
}

// ----------------------------------------------------------------------------
// 加载设备树：从数据库读取服务器/设备/单元层级结构
void MainWindow::loadDeviceTree()
{
    m_deviceTree->clear();
    QTreeWidgetItem *firstDevice = nullptr;
    for (const ServerInfo &server : m_database.loadServers()) {
        auto *serverItem = new QTreeWidgetItem(m_deviceTree, {QStringLiteral("%1(%2:%3)").arg(server.name, server.host).arg(server.port)});
        serverItem->setData(0, TypeRole, ServerNode);
        serverItem->setData(0, IdRole, server.id);
        serverItem->setExpanded(true);
        for (const DeviceInfo &device : m_database.loadDevicesByServer(server.id)) {

            auto *deviceItem = new QTreeWidgetItem(serverItem, {device.name});
            deviceItem->setData(0, TypeRole, DeviceNode);
            deviceItem->setData(0, DeviceIdRole, device.deviceId);
            deviceItem->setForeground(0, device.online ? QColor(QStringLiteral("#16a34a")) : QColor(QStringLiteral("#4b5563")));
            if (!firstDevice) firstDevice = deviceItem;

            for (const UnitInfo &unit : m_database.loadUnits(device.deviceId)) {

                auto *unitItem = new QTreeWidgetItem(deviceItem, {tr("单元 %1").arg(unit.unitIndex)});
                //setData:参数1_列号、参数2_数据类型，解释参数3的类型（文本、图标、自定义类型）、参数3：数据源；同一列不同类型还可以纵向存储
                unitItem->setData(0, TypeRole, UnitNode);
                unitItem->setData(0, DeviceIdRole, device.deviceId);
            }
        }
    }
    // 默认选中第一个设备并加载其通道
    if (firstDevice) {
        firstDevice->parent()->setExpanded(true);
        firstDevice->setExpanded(false);
        m_deviceTree->setCurrentItem(firstDevice);
        loadChannelPanel(deviceFromItem(firstDevice));
    } else {
        m_currentDevice = {};
        clearChannelPanel();
    }
}

// 根据设备信息加载右侧通道卡片网格
void MainWindow::loadChannelPanel(const DeviceInfo &device)
{
    m_currentDevice = device;
    clearChannelPanel();
    m_cards.clear();
    m_selectedCards.clear();

    const QList<ChannelInfo> channels = m_database.loadChannels(device.deviceId);
    QHash<QString, ChannelInfo> channelMap;
    for (const ChannelInfo &ch : channels) channelMap.insert(QStringLiteral("%1:%2").arg(ch.unitIndex).arg(ch.channelIndex), ch);

    // 布局：每行放2个单元，每个单元内的通道按顺序排列
    const int unitsPerRow = 2;
    const int unitRows = qCeil(device.unitCount / static_cast<double>(unitsPerRow));
    for (int row = 0; row < unitRows; ++row) {
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setHorizontalSpacing(1);
        grid->setVerticalSpacing(1);
        for (int unitOffset = 0; unitOffset < unitsPerRow; ++unitOffset) {
            const int unit = row * unitsPerRow + unitOffset + 1;
            if (unit > device.unitCount) continue;
            for (int ch = 1; ch <= device.channelsPerUnit; ++ch) {
                ChannelInfo info = channelMap.value(QStringLiteral("%1:%2").arg(unit).arg(ch));
                if (info.deviceId.isEmpty()) {
                    info.deviceId = device.deviceId;
                    info.unitIndex = unit;
                    info.channelIndex = ch;
                }
                auto *cardWidget = new ChannelCard(info, m_channelPanel);
                cardWidget->setColorPolicy(m_colorPolicy);
                cardWidget->installEventFilter(this);
                m_cards.insert(cardKey(device.deviceId, unit, ch), cardWidget);
                connect(cardWidget, &ChannelCard::contextRequested, this, &MainWindow::showChannelContextMenu);
                grid->addWidget(cardWidget, 0, unitOffset * device.channelsPerUnit + ch - 1);
            }
        }
        m_channelLayout->addLayout(grid);
    }
    m_channelLayout->addStretch();
}

// 清空通道面板布局和卡片缓存
void MainWindow::clearChannelPanel()
{
    QLayoutItem *child = nullptr;
    //每个布局（QVBoxLayout、QGridLayout 等）内部都有一个 QLayoutItem 指针列表;takeAt(int index) 的作用:只在列表中移除某个元素，不删除该元素
    while ((child = m_channelLayout->takeAt(0))) {//takeAt 就是 Qt 布局管理内部用来存取子项的方法
        if (child->layout()) {
            QLayoutItem *nested = nullptr;
            while ((nested = child->layout()->takeAt(0))) {
                delete nested->widget();
                delete nested;
            }
            delete child->layout();
        }
        delete child->widget();
        delete child;
    }
    // 无设备时显示提示标签
    if (m_currentDevice.deviceId.isEmpty()) {
        m_emptyHomeLabel = new QLabel(tr("请在左侧新建服务器和设备，然后点击设备查看通道。"), m_channelPanel);
        m_emptyHomeLabel->setAlignment(Qt::AlignCenter);
        m_channelLayout->addWidget(m_emptyHomeLabel, 1);
    }
}

// 在底部状态栏显示带时间戳的日志，同时写入数据库
void MainWindow::appendLog(const QString &message)
{
    m_logLabel->setText(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss ")) + message);
    m_database.appendDeviceLog(m_currentDevice.deviceId, QStringLiteral("INFO"), message);
}

// 更新通讯状态指示器样式
void MainWindow::updateCommsStatus(bool online)
{
    m_commLabel->setText(online ? tr("● 通讯正常") : tr("● 通讯离线"));
    m_commLabel->setStyleSheet(online ? QStringLiteral("color:#16a34a;font-weight:600;") : QStringLiteral("color:#ef4444;font-weight:600;"));
}

// 显示通道右键菜单，支持批量操作选中的通道
void MainWindow::showChannelContextMenu(const ChannelInfo &info, const QPoint &globalPos)
{
    ChannelCard *target = card(info.deviceId, info.unitIndex, info.channelIndex);
    if (target && !target->isSelected()) selectOnly(target);
    const QList<ChannelInfo> selected = selectedChannelInfos();
    const ChannelInfo primary = target ? target->info() : info;

    QMenu menu(this);
    menu.addAction(tr("综合信息"), this, [this, primary] {
        ChannelCard *c = card(primary.deviceId, primary.unitIndex, primary.channelIndex);
        openChannelInfo(primary, c ? c->latestSample() : ChannelSample{});
    });
    // 根据通道状态显示相应操作
    if (primary.state == ChannelState::Running) {
        menu.addAction(tr("停止测试"), this, [this, selected] { for (const ChannelInfo &item : selected) stopChannel(item); });
        menu.addAction(tr("暂停测试"), this, [this, selected] { for (const ChannelInfo &item : selected) pauseChannel(item); });
    } else if (primary.state == ChannelState::Paused) {
        menu.addAction(tr("恢复测试"), this, [this, selected] { for (const ChannelInfo &item : selected) resumeChannel(item); });
        menu.addAction(tr("停止测试"), this, [this, selected] { for (const ChannelInfo &item : selected) stopChannel(item); });
    } else {
        menu.addAction(tr("启动测试"), this, [this, selected] { for (const ChannelInfo &item : selected) startChannel(item); });
    }
    menu.addSeparator();
    menu.addAction(tr("通道数据"), this, [this, primary] { openChannelData(primary); });
    menu.addAction(tr("条码录入"), this, [this, primary] { editBarcode(primary); });
    menu.exec(globalPos);
}

// 选中单个卡片，清空其他选择
void MainWindow::selectOnly(ChannelCard *cardWidget)
{
    clearSelection();
    if (cardWidget) {
        cardWidget->setSelected(true);
        m_selectedCards.insert(cardWidget);
    }
}

// 切换卡片的选中状态（支持 Ctrl / Shift 多选）
void MainWindow::toggleCard(ChannelCard *cardWidget, Qt::KeyboardModifiers modifiers)
{
    if (!cardWidget) return;
    if (!(modifiers & (Qt::ControlModifier | Qt::ShiftModifier)) && m_selectedCards.size() > 1) clearSelection();
    const bool next = !cardWidget->isSelected();
    if (!(modifiers & (Qt::ControlModifier | Qt::ShiftModifier))) clearSelection();
    cardWidget->setSelected(next);
    if (next) m_selectedCards.insert(cardWidget);
    else m_selectedCards.remove(cardWidget);
}

// 清除所有卡片选中状态
void MainWindow::clearSelection()
{
    for (ChannelCard *cardWidget : std::as_const(m_selectedCards)) {
        if (cardWidget) cardWidget->setSelected(false);
    }
    m_selectedCards.clear();
}

// 根据框选矩形区域选中卡片
void MainWindow::applyRubberBandSelection()
{
    if (!m_rubberBand) return;
    const QRect rect = m_rubberBand->geometry();
    clearSelection();
    for (ChannelCard *cardWidget : std::as_const(m_cards)) {
        if (cardWidget && rect.intersects(cardWidget->geometry())) {
            cardWidget->setSelected(true);
            m_selectedCards.insert(cardWidget);
        }
    }
}

// 开始框选（记录起始点，创建橡胶框）
void MainWindow::beginRubberBand(const QPoint &panelPos)
{
    m_dragStart = panelPos;
    m_draggingSelection = false;
    if (!m_rubberBand) m_rubberBand = new QRubberBand(QRubberBand::Rectangle, m_channelPanel);
    m_rubberBand->setGeometry(QRect(m_dragStart, QSize()));
}

// 更新框选矩形显示
void MainWindow::updateRubberBand(const QPoint &panelPos)
{
    if (!m_rubberBand) return;
    if (!m_draggingSelection && (panelPos - m_dragStart).manhattanLength() < QApplication::startDragDistance()) return;
    m_draggingSelection = true;
    m_rubberBand->setGeometry(QRect(m_dragStart, panelPos).normalized());
    if (!m_rubberBand->isVisible()) m_rubberBand->show();
}

// 完成框选或单击选择
void MainWindow::finishRubberBand(const QPoint &panelPos, ChannelCard *releasedCard, Qt::KeyboardModifiers modifiers)
{
    Q_UNUSED(panelPos)
    if (m_rubberBand && m_rubberBand->isVisible() && m_draggingSelection) {
        applyRubberBandSelection();
        m_rubberBand->hide();
    } else if (releasedCard) {
        toggleCard(releasedCard, modifiers);
    }
    m_draggingSelection = false;
}

// 获取当前所有选中卡片的通道信息列表
QList<ChannelInfo> MainWindow::selectedChannelInfos() const
{
    QList<ChannelInfo> infos;
    for (ChannelCard *cardWidget : std::as_const(m_selectedCards)) {
        if (cardWidget) infos.append(cardWidget->info());
    }
    return infos;
}

// 批量启动选中的通道测试
void MainWindow::startSelectedChannels()
{
    const QList<ChannelInfo> infos = selectedChannelInfos();
    if (infos.isEmpty()) {
        QMessageBox::information(this, tr("启动测试"), tr("请先选择一个或多个通道。"));
        return;
    }
    for (const ChannelInfo &info : infos) startChannel(info);
}

// 更新设备树中当前设备节点的在线状态（绿色/灰色）
void MainWindow::updateCurrentDeviceTreeState(bool online)
{
    if (!m_deviceTree || m_currentDevice.deviceId.isEmpty()) return;
    const QList<QTreeWidgetItem *> items = m_deviceTree->findItems(QStringLiteral("*"), Qt::MatchWildcard | Qt::MatchRecursive);
    for (QTreeWidgetItem *item : items) {
        if (item->data(0, TypeRole).toInt() == DeviceNode && item->data(0, DeviceIdRole).toString() == m_currentDevice.deviceId) {
            item->setForeground(0, online ? QColor(QStringLiteral("#16a34a")) : QColor(QStringLiteral("#4b5563")));
            break;
        }
    }
}

// 根据设备ID、单元序号、通道序号查找对应的卡片控件
ChannelCard *MainWindow::card(const QString &deviceId, int unitIndex, int channelIndex) const
{
    return m_cards.value(cardKey(deviceId, unitIndex, channelIndex), nullptr);
}

DeviceInfo MainWindow::currentDevice() const
{
    return m_currentDevice;
}

// 从树节点提取设备信息
DeviceInfo MainWindow::deviceFromItem(QTreeWidgetItem *item) const
{
    if (!item) return {};
    const QString deviceId = item->data(0, DeviceIdRole).toString();
    for (const DeviceInfo &device : m_database.loadDevices()) {
        if (device.deviceId == deviceId) return device;
    }
    return {};
}

// 向上查找节点所属的服务器ID
qint64 MainWindow::serverIdFromItem(QTreeWidgetItem *item) const
{
    while (item) {
        if (item->data(0, TypeRole).toInt() == ServerNode) return item->data(0, IdRole).toLongLong();
        item = item->parent();
    }
    return 0;
}

// 对话框：新建服务器
bool MainWindow::createServerDialog(qint64 *serverId)
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("新建服务器"));
    auto *layout = new QFormLayout(&dialog);
    QLineEdit name(QStringLiteral("本机服务器"), &dialog);
    QLineEdit host(QStringLiteral("127.0.0.1"), &dialog);
    QSpinBox port(&dialog);
    port.setRange(1000, 65535);
    port.setValue(m_portSpin ? m_portSpin->value() : m_database.config().virtualServer.port);
    QCheckBox enabled(tr("启用"), &dialog);
    enabled.setChecked(true);
    layout->addRow(tr("服务器名称"), &name);
    layout->addRow(tr("服务器IP"), &host);
    layout->addRow(tr("服务器端口"), &port);
    layout->addRow(QString(), &enabled);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return false;
    const qint64 id = m_database.addServer(name.text().trimmed(), host.text().trimmed(), port.value(), enabled.isChecked());
    if (serverId) *serverId = id;
    return id > 0;
}

// 对话框：新建设备（可关联已有服务器或新建）
bool MainWindow::createDeviceDialog(qint64 preferredServerId)
{
    ServerInfo server;
    if (preferredServerId > 0) {
        for (const ServerInfo &candidate : m_database.loadServers()) if (candidate.id == preferredServerId) server = candidate;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(tr("新建设备"));
    auto *layout = new QFormLayout(&dialog);
    QLineEdit serverName(server.name.isEmpty() ? QStringLiteral("本机服务器") : server.name, &dialog);
    QLineEdit serverHost(server.host.isEmpty() ? QStringLiteral("127.0.0.1") : server.host, &dialog);
    QSpinBox serverPort(&dialog);
    serverPort.setRange(1000, 65535);
    serverPort.setValue(server.port > 0 ? server.port : (m_portSpin ? m_portSpin->value() : 9001));
    if (preferredServerId > 0) {
        serverName.setReadOnly(true);
        serverHost.setReadOnly(true);
        serverPort.setEnabled(false);
    }
    QLineEdit deviceId(QStringLiteral("R42F-10-103"), &dialog);
    QLineEdit deviceName(QStringLiteral("R42F-10-103"), &dialog);
    QSpinBox unitCount(&dialog);
    unitCount.setRange(1, 100);
    unitCount.setValue(10);
    QSpinBox channelsPerUnit(&dialog);
    channelsPerUnit.setRange(1, 128);
    channelsPerUnit.setValue(8);
    QDoubleSpinBox maxCurrent(&dialog);
    maxCurrent.setRange(0.1, 10000);
    maxCurrent.setValue(30);
    maxCurrent.setSuffix(QStringLiteral(" A"));
    layout->addRow(tr("服务器名称"), &serverName);
    layout->addRow(tr("服务器IP"), &serverHost);
    layout->addRow(tr("服务器端口"), &serverPort);
    layout->addRow(tr("设备编号"), &deviceId);
    layout->addRow(tr("设备名称"), &deviceName);
    layout->addRow(tr("单元数"), &unitCount);
    layout->addRow(tr("单元通道数"), &channelsPerUnit);
    layout->addRow(tr("最大电流"), &maxCurrent);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return false;

    qint64 serverId = preferredServerId;
    if (serverId <= 0) serverId = m_database.addServer(serverName.text().trimmed(), serverHost.text().trimmed(), serverPort.value(), true);
    if (serverId <= 0) return false;
    return m_database.addDeviceWithTopology(serverId, deviceId.text().trimmed(), deviceName.text().trimmed(), serverHost.text().trimmed(), serverPort.value(), unitCount.value(), channelsPerUnit.value(), maxCurrent.value());
}

// 打开颜色配置对话框，允许自定义通道状态颜色
void MainWindow::openColorConfig()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("通道颜色配置"));
    auto *layout = new QFormLayout(&dialog);
    auto addColorButton = [&](const QString &label, QString *value) {
        auto *button = new QPushButton(*value, &dialog);
        button->setStyleSheet(QStringLiteral("background:%1;").arg(*value));
        connect(button, &QPushButton::clicked, &dialog, [button, value] {
            const QColor color = QColorDialog::getColor(QColor(*value), button);
            if (color.isValid()) {
                *value = color.name();
                button->setText(*value);
                button->setStyleSheet(QStringLiteral("background:%1;").arg(*value));
            }
        });
        layout->addRow(label, button);
    };
    ChannelColorPolicy policy = m_colorPolicy;
    addColorButton(tr("搁置/待测"), &policy.rest);
    addColorButton(tr("恒流充电"), &policy.cc);
    addColorButton(tr("恒流放电"), &policy.dc);
    addColorButton(tr("暂停"), &policy.paused);
    addColorButton(tr("选中边框"), &policy.selectedBorder);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        m_colorPolicy = policy;
        m_database.saveColorPolicy(policy);
        for (ChannelCard *cardWidget : std::as_const(m_cards)) cardWidget->setColorPolicy(policy);
    }
}

// 连接当前选中设备
void MainWindow::connectSelectedDevice()
{
    DeviceInfo device = deviceFromItem(m_deviceTree->currentItem());
    if (device.deviceId.isEmpty()) return;
    m_currentDevice = device;
    m_server->setTopology(device.deviceId, device.unitCount, device.channelsPerUnit);
    m_client->connectToDevice(device);
}

// 收到单个通道的采样数据，暂存到缓冲区
void MainWindow::handleSample(const ChannelSample &sample)
{
    if (sample.deviceId != m_currentDevice.deviceId) return;
    m_pendingSamples.insert(cardKey(sample.deviceId, sample.unitIndex, sample.channelIndex), sample);
}

// 定时将缓冲的采样数据刷新到卡片UI
void MainWindow::flushPendingSamples()
{
    if (m_pendingSamples.isEmpty()) return;
    const QHash<QString, ChannelSample> pending = std::exchange(m_pendingSamples, {});
    for (auto it = pending.cbegin(); it != pending.cend(); ++it) {
        const ChannelSample &sample = it.value();
        if (ChannelCard *c = card(sample.deviceId, sample.unitIndex, sample.channelIndex)) {
            c->updateSample(sample);
        }
    }
}

// 启动通道测试：创建测试记录、更新卡片状态、发送指令给设备
void MainWindow::startChannel(const ChannelInfo &info)
{
    m_database.createTestRecord(info.deviceId, info.unitIndex, info.channelIndex, info.barcode);
    if (ChannelCard *c = card(info.deviceId, info.unitIndex, info.channelIndex)) c->setState(ChannelState::Running);
    m_client->sendCommand(QStringLiteral("start"), info.deviceId, info.unitIndex, info.channelIndex);
}

// 暂停通道测试
void MainWindow::pauseChannel(const ChannelInfo &info)
{
    m_database.updateTestState(info.deviceId, info.unitIndex, info.channelIndex, ChannelState::Paused);
    if (ChannelCard *c = card(info.deviceId, info.unitIndex, info.channelIndex)) c->setState(ChannelState::Paused);
    m_client->sendCommand(QStringLiteral("pause"), info.deviceId, info.unitIndex, info.channelIndex);
}

// 恢复暂停的通道测试
void MainWindow::resumeChannel(const ChannelInfo &info)
{
    m_database.updateTestState(info.deviceId, info.unitIndex, info.channelIndex, ChannelState::Running);
    if (ChannelCard *c = card(info.deviceId, info.unitIndex, info.channelIndex)) c->setState(ChannelState::Running);
    m_client->sendCommand(QStringLiteral("resume"), info.deviceId, info.unitIndex, info.channelIndex);
}

// 停止通道测试
void MainWindow::stopChannel(const ChannelInfo &info)
{
    m_database.updateTestState(info.deviceId, info.unitIndex, info.channelIndex, ChannelState::Stopped);
    if (ChannelCard *c = card(info.deviceId, info.unitIndex, info.channelIndex)) c->setState(ChannelState::Stopped);
    m_client->sendCommand(QStringLiteral("stop"), info.deviceId, info.unitIndex, info.channelIndex);
}

// 弹出条码录入对话框
void MainWindow::editBarcode(const ChannelInfo &info)
{
    bool ok = false;
    const QString barcode = QInputDialog::getText(this, tr("条码录入"), tr("通道条码"), QLineEdit::Normal, info.barcode, &ok);
    if (!ok) return;
    m_database.setChannelBarcode(info.deviceId, info.unitIndex, info.channelIndex, barcode);
    const ChannelInfo fresh = m_database.channelInfo(info.deviceId, info.unitIndex, info.channelIndex);
    if (ChannelCard *c = card(info.deviceId, info.unitIndex, info.channelIndex)) c->setBarcode(fresh.barcode, fresh.tableName);
}

// 打开通道数据曲线窗口
void MainWindow::openChannelData(const ChannelInfo &info)
{
    auto *window = new ChannelDataWindow(m_database, m_database.channelInfo(info.deviceId, info.unitIndex, info.channelIndex), this);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
}

// 打开通道综合信息对话框
void MainWindow::openChannelInfo(const ChannelInfo &info, const ChannelSample &sample)
{
    ChannelInfo fresh = m_database.channelInfo(info.deviceId, info.unitIndex, info.channelIndex);
    ChannelInfoDialog dialog(fresh, sample, this);
    dialog.exec();
}