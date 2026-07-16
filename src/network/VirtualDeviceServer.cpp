#include "network/VirtualDeviceServer.h"

#include "network/Protocol.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QRandomGenerator>
#include <QRunnable>
#include <QtMath>

//匿名命名空间(文件级别的private（命名空间内的函数和变量不用在头文件中定义）,当前cpp内随便访问命名空间内的函数和变量；可以和别的文件中的变量重名)
namespace {
constexpr qint64 StepDurationMs = 10 * 1000;
constexpr int MaxLoopCount = 100;

class UnitSampleTask final : public QRunnable
{
public:
    UnitSampleTask(VirtualDeviceServer *server, int unitIndex)
        : m_server(server)
        , m_unitIndex(unitIndex)
    {
    }

    void run() override
    {
        if (!m_server) return;
        const SampleBatch batch = m_server->buildUnitBatch(m_unitIndex);
        QMetaObject::invokeMethod(m_server, [server = m_server, batch] {
            server->deliverBatch(batch);
        }, Qt::QueuedConnection);
    }

private:
    VirtualDeviceServer *m_server = nullptr;
    int m_unitIndex = 1;
};

double randomNoise(double amplitude)
{
    const double ratio = QRandomGenerator::global()->bounded(2001) / 1000.0 - 1.0;
    return ratio * amplitude;
}

double clampVoltage(double value)
{
    return qBound(2.8, value, 4.3);
}

double initialVoltage(int unitIndex, int channelIndex)
{
    return 3.695 + ((unitIndex * 17 + channelIndex * 11) % 30) * 0.0002;
}

QString workModeForStep(int step)
{
    static const QStringList modes{
        QStringLiteral("搁置"),
        QStringLiteral("CC"),
        QStringLiteral("搁置"),
        QStringLiteral("DC"),
        QStringLiteral("搁置")
    };
    return modes.at(qBound(0, step, modes.size() - 1));
}
}

VirtualDeviceServer::VirtualDeviceServer(QObject *parent)
    : QObject(parent)
{
    m_pool.setMaxThreadCount(m_unitCount);
    m_timer.setInterval(m_sampleIntervalMs);
    connect(&m_server, &QTcpServer::newConnection, this, &VirtualDeviceServer::acceptClient);
    connect(&m_timer, &QTimer::timeout, this, &VirtualDeviceServer::dispatchUnitTasks);
}

VirtualDeviceServer::~VirtualDeviceServer()
{
    stop();
    m_pool.waitForDone(1500);
}

bool VirtualDeviceServer::start(quint16 port)
{
    if (m_server.isListening()) return true;
    const bool ok = m_server.listen(QHostAddress::Any, port);
    if (ok) emit logMessage(tr("虚拟服务端已启动，端口 %1").arg(port));
    return ok;
}

void VirtualDeviceServer::stop()
{
    m_timer.stop();
    m_pool.clear();
    m_pool.waitForDone(1000);
    for (QTcpSocket *client : std::as_const(m_clients)) {
        client->disconnectFromHost();
        client->deleteLater();
    }
    m_clients.clear();
    m_server.close();
    emit logMessage(tr("虚拟服务端已停止"));
}

bool VirtualDeviceServer::isRunning() const
{
    return m_server.isListening();
}

void VirtualDeviceServer::setSampleInterval(int ms)
{
    m_sampleIntervalMs = qMax(20, ms);
    m_timer.setInterval(m_sampleIntervalMs);
}

int VirtualDeviceServer::sampleInterval() const
{
    return m_sampleIntervalMs;
}

void VirtualDeviceServer::setSamplingEnabled(bool enabled)
{
    if (enabled) m_timer.start();
    else m_timer.stop();
}

void VirtualDeviceServer::setTopology(const QString &deviceId, int unitCount, int channelsPerUnit)
{
    m_deviceId = deviceId;
    m_unitCount = qMax(1, unitCount);
    m_channelsPerUnit = qMax(1, channelsPerUnit);
    m_pool.setMaxThreadCount(m_unitCount);
}

void VirtualDeviceServer::startTest(const QString &deviceId, int unitIndex, int channelIndex)
{
    QMutexLocker locker(&m_runtimeMutex);
    Runtime &rt = m_runtime[key(deviceId, unitIndex, channelIndex)];
    const double startVoltage = rt.voltage > 0.1 ? rt.voltage : initialVoltage(unitIndex, channelIndex);
    rt.state = ChannelState::Running;
    rt.loop = 1;
    rt.step = 0;
    rt.runtimeMs = 0;
    rt.stepElapsedMs = 0;
    rt.lastSampleTime = QDateTime::currentDateTime();
    rt.baseVoltage = startVoltage;
    rt.voltage = startVoltage;
    rt.capacity = 0.0;
    rt.energy = 0.0;
}

void VirtualDeviceServer::pauseTest(const QString &deviceId, int unitIndex, int channelIndex)
{
    QMutexLocker locker(&m_runtimeMutex);
    Runtime &rt = m_runtime[key(deviceId, unitIndex, channelIndex)];
    rt.state = ChannelState::Paused;
    rt.lastSampleTime = QDateTime::currentDateTime();
}

void VirtualDeviceServer::resumeTest(const QString &deviceId, int unitIndex, int channelIndex)
{
    QMutexLocker locker(&m_runtimeMutex);
    Runtime &rt = m_runtime[key(deviceId, unitIndex, channelIndex)];
    rt.state = ChannelState::Running;
    rt.lastSampleTime = QDateTime::currentDateTime();
}

void VirtualDeviceServer::stopTest(const QString &deviceId, int unitIndex, int channelIndex)
{
    QMutexLocker locker(&m_runtimeMutex);
    Runtime &rt = m_runtime[key(deviceId, unitIndex, channelIndex)];
    rt.state = ChannelState::Stopped;
    rt.runtimeMs = 0;
    rt.stepElapsedMs = 0;
    rt.lastSampleTime = QDateTime::currentDateTime();
}

QString VirtualDeviceServer::key(const QString &deviceId, int unitIndex, int channelIndex) const
{
    return QStringLiteral("%1:%2:%3").arg(deviceId).arg(unitIndex).arg(channelIndex);
}
//acceptClient:接收客户端
void VirtualDeviceServer::acceptClient()
{
    while (QTcpSocket *client = m_server.nextPendingConnection()) {
        m_clients.append(client);
        connect(client, &QTcpSocket::readyRead, this, &VirtualDeviceServer::readClientCommand);
        connect(client, &QTcpSocket::disconnected, this, [this, client] {
            m_clients.removeAll(client);
            client->deleteLater();
        });
        emit logMessage(tr("上位机已连接虚拟服务端"));
    }
}

void VirtualDeviceServer::readClientCommand()
{
    // sender()：QObject 的成员函数（socket是记录在每个线程的数据区，多线程并发也不会乱），在槽中调用时返回发射当前信号的对象指针，
    // 这里用于获取触发 readyRead() 的那个客户端 socket
    auto *client = qobject_cast<QTcpSocket *>(sender());
    if (!client) return;
    const QList<QByteArray> lines = client->readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.trimmed().isEmpty()) continue;
        const QJsonObject root = QJsonDocument::fromJson(line).object();
        const QString command = root.value(QStringLiteral("command")).toString();
        const QString deviceId = root.value(QStringLiteral("deviceId")).toString();
        const int unit = root.value(QStringLiteral("unitIndex")).toInt();
        const int channel = root.value(QStringLiteral("channelIndex")).toInt();
        if (command == QStringLiteral("start")) startTest(deviceId, unit, channel);
        else if (command == QStringLiteral("pause")) pauseTest(deviceId, unit, channel);
        else if (command == QStringLiteral("resume")) resumeTest(deviceId, unit, channel);
        else if (command == QStringLiteral("stop")) stopTest(deviceId, unit, channel);
    }
}

void VirtualDeviceServer::dispatchUnitTasks()
{
    if (m_clients.isEmpty() || m_deviceId.isEmpty()) return;

    // One task per unit: generation is parallel, socket writing remains on this QObject thread.
    for (int unit = 1; unit <= m_unitCount; ++unit) {
        m_pool.start(new UnitSampleTask(this, unit));
    }
}

void VirtualDeviceServer::deliverBatch(const SampleBatch &batch)
{
    if (batch.deviceId != m_deviceId || m_clients.isEmpty()) return;

    const QByteArray payload = Protocol::encodeSampleBatch(batch);
    for (QTcpSocket *client : std::as_const(m_clients)) {
        if (client->state() == QAbstractSocket::ConnectedState) {
            client->write(payload);
        }
    }
}

SampleBatch VirtualDeviceServer::buildUnitBatch(int unitIndex)
{
    SampleBatch batch;
    batch.deviceId = m_deviceId;
    batch.unitIndex = unitIndex;

    const int intervalMs = m_sampleIntervalMs;
    batch.channels.reserve(m_channelsPerUnit);
    for (int ch = 1; ch <= m_channelsPerUnit; ++ch) {
        batch.channels.append(buildSampleLocked(batch.deviceId, unitIndex, ch, intervalMs));
    }
    return batch;
}

ChannelSample VirtualDeviceServer::buildSampleLocked(const QString &deviceId, int unitIndex, int channelIndex, int intervalMs)
{
    QMutexLocker locker(&m_runtimeMutex);
    Runtime &rt = m_runtime[key(deviceId, unitIndex, channelIndex)];
    const QDateTime now = QDateTime::currentDateTime();
    if (!rt.lastSampleTime.isValid()) {
        rt.lastSampleTime = now;
        rt.baseVoltage = initialVoltage(unitIndex, channelIndex);
        rt.voltage = rt.baseVoltage;
    }

    qint64 deltaMs = rt.lastSampleTime.msecsTo(now);
    deltaMs = qBound<qint64>(0, deltaMs, 5000LL);
    rt.lastSampleTime = now;
    const double deltaSeconds = deltaMs / 1000.0;

    ChannelSample sample;
    sample.deviceId = deviceId;
    sample.unitIndex = unitIndex;
    sample.channelIndex = channelIndex;
    sample.pickupTime = now;

    if (rt.state == ChannelState::Waiting || rt.state == ChannelState::Stopped) {
        rt.state = ChannelState::Waiting;
        rt.voltage = clampVoltage(rt.voltage + (rt.baseVoltage - rt.voltage) * 0.08 + randomNoise(0.00035));
        sample.state = ChannelState::Waiting;
        sample.workMode = QStringLiteral("待测");
        sample.voltage = rt.voltage;
        sample.current = randomNoise(0.02);
        return sample;
    }

    if (rt.state == ChannelState::Paused) {
        sample.state = ChannelState::Paused;
        sample.workMode = QStringLiteral("暂停");
        sample.voltage = rt.voltage + randomNoise(0.00015);
        sample.current = 0.0;
        sample.runtime = rt.runtimeMs;
        sample.stepRuntime = rt.stepElapsedMs;
        sample.capacity = rt.capacity;
        sample.energy = rt.energy;
        return sample;
    }

    rt.runtimeMs += deltaMs;
    rt.stepElapsedMs += deltaMs;
    while (rt.stepElapsedMs >= StepDurationMs && rt.state == ChannelState::Running) {
        rt.stepElapsedMs -= StepDurationMs;
        rt.step++;
        if (rt.step >= 5) {
            rt.step = 0;
            rt.loop++;
            if (rt.loop > MaxLoopCount) {
                rt.state = ChannelState::Stopped;
            }
        }
    }

    if (rt.state == ChannelState::Stopped) {
        sample.state = ChannelState::Stopped;
        sample.workMode = QStringLiteral("完成");
        sample.voltage = rt.voltage;
        sample.runtime = rt.runtimeMs;
        sample.stepRuntime = StepDurationMs;
        sample.capacity = rt.capacity;
        sample.energy = rt.energy;
        return sample;
    }

    sample.state = ChannelState::Running;
    sample.workMode = workModeForStep(rt.step);
    sample.stepIndex = rt.step + 1;
    sample.loopIndex = rt.loop;
    sample.executeIndex = static_cast<int>(rt.runtimeMs / qMax(1, intervalMs));
    sample.runtime = rt.runtimeMs;
    sample.stepRuntime = rt.stepElapsedMs;

    if (rt.step == 1) {
        sample.current = 29000.0;
        rt.voltage += 0.0016 * deltaSeconds + randomNoise(0.00012);
    } else if (rt.step == 3) {
        sample.current = -29000.0;
        rt.voltage -= 0.0018 * deltaSeconds + randomNoise(0.00012);
    } else {
        sample.current = randomNoise(0.05);
        if (rt.step == 0) {
            rt.voltage += (rt.baseVoltage - rt.voltage) * 0.025 + randomNoise(0.0001);
        } else if (rt.step == 2) {
            rt.voltage -= 0.00045 * deltaSeconds;
        } else if (rt.step == 4) {
            rt.voltage += 0.00035 * deltaSeconds;
        }
    }

    rt.voltage = clampVoltage(rt.voltage);
    const double absCurrent = qAbs(sample.current);
    rt.capacity += absCurrent * deltaMs / 3600000.0;
    rt.energy += absCurrent * rt.voltage * deltaMs / 3600000.0;

    sample.voltage = rt.voltage;
    sample.capacity = rt.capacity;
    sample.energy = rt.energy;
    sample.temp = 25.0 + qSin(rt.runtimeMs / 30000.0) * 1.2 + randomNoise(0.05);
    return sample;
}
