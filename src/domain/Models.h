#pragma once

#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QString>

enum class ChannelState
{
    Waiting,
    Running,
    Paused,
    Stopped,
    Offline
};

inline QString channelStateText(ChannelState state)
{
    switch (state) {
    case ChannelState::Waiting: return QStringLiteral("待测");
    case ChannelState::Running: return QStringLiteral("运行中");
    case ChannelState::Paused: return QStringLiteral("暂停");
    case ChannelState::Stopped: return QStringLiteral("停止");
    case ChannelState::Offline: return QStringLiteral("离线");
    }
    return QStringLiteral("未知");
}

struct ServerInfo
{
    qint64 id = 0;
    QString name;
    QString host = QStringLiteral("127.0.0.1");
    int port = 9001;
    bool enabled = true;
    QDateTime createdAt;
};

struct DeviceInfo
{
    qint64 id = 0;
    qint64 serverId = 0;
    QString deviceId;
    QString name;
    QString host = QStringLiteral("127.0.0.1");
    int port = 9001;
    int unitCount = 10;
    int channelsPerUnit = 8;
    double maxCurrent = 30.0;
    bool online = false;
};

struct UnitInfo
{
    qint64 id = 0;
    qint64 deviceDbId = 0;
    QString deviceId;
    int unitIndex = 1;
    QString name;
};

struct ChannelInfo
{
    qint64 id = 0;
    QString deviceId;
    int unitIndex = 1;
    int channelIndex = 1;
    QString barcode;
    QString tableName;
    ChannelState state = ChannelState::Waiting;
};

struct ChannelSample
{
    QString deviceId;
    int unitIndex = 1;
    int channelIndex = 1;
    ChannelState state = ChannelState::Waiting;
    QString workMode = QStringLiteral("搁置");
    int stepIndex = 0;
    int loopIndex = 0;
    int executeIndex = 0;
    double voltage = 3.700;
    double current = 0.0;
    double capacity = 0.0;
    double energy = 0.0;
    double temp = 25.0;
    qint64 runtime = 0;
    qint64 stepRuntime = 0;
    QDateTime pickupTime = QDateTime::currentDateTime();
};

struct SampleBatch
{
    QString deviceId;
    int unitIndex = 1;
    QList<ChannelSample> channels;
};

struct ChannelColorPolicy
{
    QString waiting = QStringLiteral("#dff2fb");
    QString rest = QStringLiteral("#dff2fb");
    QString cc = QStringLiteral("#dff4df");
    QString dc = QStringLiteral("#ffe9b8");
    QString paused = QStringLiteral("#f7e8a4");
    QString stopped = QStringLiteral("#d7dde7");
    QString offline = QStringLiteral("#cbd5e1");
    QString selectedBorder = QStringLiteral("#60a5fa");
};

Q_DECLARE_METATYPE(ServerInfo)
Q_DECLARE_METATYPE(DeviceInfo)
Q_DECLARE_METATYPE(ChannelInfo)
Q_DECLARE_METATYPE(ChannelSample)
Q_DECLARE_METATYPE(SampleBatch)
