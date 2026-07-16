#pragma once

#include "domain/Models.h"

#include <QByteArray>
#include <QJsonObject>

class Protocol
{
public:
    static QByteArray encodeSampleBatch(const SampleBatch &batch);
    static bool decodeSampleBatch(const QByteArray &line, SampleBatch *batch);
    static QByteArray encodeCommand(const QString &command, const QString &deviceId, int unitIndex, int channelIndex);
    static QString stateToWire(ChannelState state);
    static ChannelState stateFromWire(const QString &state);
};
