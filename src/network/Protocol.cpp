#include "network/Protocol.h"

#include <QJsonArray>
#include <QJsonDocument>

QByteArray Protocol::encodeSampleBatch(const SampleBatch &batch)
{
    QJsonArray channels;
    for (const ChannelSample &sample : batch.channels) {
        QJsonObject item;
        item.insert(QStringLiteral("channelIndex"), sample.channelIndex);
        item.insert(QStringLiteral("state"), stateToWire(sample.state));
        item.insert(QStringLiteral("workMode"), sample.workMode);
        item.insert(QStringLiteral("stepIndex"), sample.stepIndex);
        item.insert(QStringLiteral("loopIndex"), sample.loopIndex);
        item.insert(QStringLiteral("executeIndex"), sample.executeIndex);
        item.insert(QStringLiteral("voltage"), sample.voltage);
        item.insert(QStringLiteral("current"), sample.current);
        item.insert(QStringLiteral("capacity"), sample.capacity);
        item.insert(QStringLiteral("energy"), sample.energy);
        item.insert(QStringLiteral("temp"), sample.temp);
        item.insert(QStringLiteral("runtime"), QString::number(sample.runtime));
        item.insert(QStringLiteral("stepRuntime"), QString::number(sample.stepRuntime));
        item.insert(QStringLiteral("pickupTime"), sample.pickupTime.toString(Qt::ISODateWithMs));
        channels.append(item);
    }

    QJsonObject root;
    root.insert(QStringLiteral("type"), QStringLiteral("sample_batch"));
    root.insert(QStringLiteral("deviceId"), batch.deviceId);
    root.insert(QStringLiteral("unitIndex"), batch.unitIndex);
    root.insert(QStringLiteral("channels"), channels);
    return QJsonDocument(root).toJson(QJsonDocument::Compact) + '\n';
}

bool Protocol::decodeSampleBatch(const QByteArray &line, SampleBatch *batch)
{
    const QJsonObject root = QJsonDocument::fromJson(line).object();
    if (root.value(QStringLiteral("type")).toString() != QStringLiteral("sample_batch")) {
        return false;
    }

    batch->deviceId = root.value(QStringLiteral("deviceId")).toString();
    batch->unitIndex = root.value(QStringLiteral("unitIndex")).toInt();
    batch->channels.clear();

    const QJsonArray channels = root.value(QStringLiteral("channels")).toArray();
    for (const QJsonValue &value : channels) {
        const QJsonObject item = value.toObject();
        ChannelSample sample;
        sample.deviceId = batch->deviceId;
        sample.unitIndex = batch->unitIndex;
        sample.channelIndex = item.value(QStringLiteral("channelIndex")).toInt();
        sample.state = stateFromWire(item.value(QStringLiteral("state")).toString());
        sample.workMode = item.value(QStringLiteral("workMode")).toString();
        sample.stepIndex = item.value(QStringLiteral("stepIndex")).toInt();
        sample.loopIndex = item.value(QStringLiteral("loopIndex")).toInt();
        sample.executeIndex = item.value(QStringLiteral("executeIndex")).toInt();
        sample.voltage = item.value(QStringLiteral("voltage")).toDouble();
        sample.current = item.value(QStringLiteral("current")).toDouble();
        sample.capacity = item.value(QStringLiteral("capacity")).toDouble();
        sample.energy = item.value(QStringLiteral("energy")).toDouble();
        sample.temp = item.value(QStringLiteral("temp")).toDouble();
        sample.runtime = item.value(QStringLiteral("runtime")).toString().toLongLong();
        sample.stepRuntime = item.value(QStringLiteral("stepRuntime")).toString().toLongLong();
        sample.pickupTime = QDateTime::fromString(item.value(QStringLiteral("pickupTime")).toString(), Qt::ISODateWithMs);
        if (!sample.pickupTime.isValid()) sample.pickupTime = QDateTime::currentDateTime();
        batch->channels.append(sample);
    }
    return true;
}

QByteArray Protocol::encodeCommand(const QString &command, const QString &deviceId, int unitIndex, int channelIndex)
{
    QJsonObject root;
    root.insert(QStringLiteral("type"), QStringLiteral("command"));
    root.insert(QStringLiteral("command"), command);
    root.insert(QStringLiteral("deviceId"), deviceId);
    root.insert(QStringLiteral("unitIndex"), unitIndex);
    root.insert(QStringLiteral("channelIndex"), channelIndex);
    return QJsonDocument(root).toJson(QJsonDocument::Compact) + '\n';
}

QString Protocol::stateToWire(ChannelState state)
{
    switch (state) {
    case ChannelState::Running: return QStringLiteral("RUNNING");
    case ChannelState::Paused: return QStringLiteral("PAUSED");
    case ChannelState::Stopped: return QStringLiteral("STOPPED");
    case ChannelState::Offline: return QStringLiteral("OFFLINE");
    case ChannelState::Waiting: return QStringLiteral("WAITING");
    }
    return QStringLiteral("WAITING");
}

ChannelState Protocol::stateFromWire(const QString &state)
{
    if (state == QStringLiteral("RUNNING")) return ChannelState::Running;
    if (state == QStringLiteral("PAUSED")) return ChannelState::Paused;
    if (state == QStringLiteral("STOPPED")) return ChannelState::Stopped;
    if (state == QStringLiteral("OFFLINE")) return ChannelState::Offline;
    return ChannelState::Waiting;
}
