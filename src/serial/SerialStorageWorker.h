#pragma once

#include <atomic>

#include <QList>
#include <QThread>

#include "serial/SerialPacket.h"

class SerialPacketQueue;

class SerialStorageWorker : public QThread
{
    Q_OBJECT

public:
    explicit SerialStorageWorker(SerialPacketQueue &queue, QObject *parent = nullptr);
    ~SerialStorageWorker() override;

    void stop();
    static bool initializeTable();
    static QList<SerialPacket> loadRecentPackets(int limit = 200);

protected:
    void run() override;

private:
    bool insertPacket(const QString &connectionName, const SerialPacket &packet);

    SerialPacketQueue &m_queue;
    std::atomic_bool m_stopRequested = false;
};
