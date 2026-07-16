#include "serial/SerialPacketQueue.h"

#include <QMutexLocker>

void SerialPacketQueue::enqueue(const SerialPacket &packet)
{
    QMutexLocker locker(&m_mutex);
    m_packets.enqueue(packet);
}

bool SerialPacketQueue::tryDequeue(SerialPacket *packet)
{
    QMutexLocker locker(&m_mutex);
    if (m_packets.isEmpty()) {
        return false;
    }

    *packet = m_packets.dequeue();
    return true;
}

bool SerialPacketQueue::isEmpty() const
{
    QMutexLocker locker(&m_mutex);
    return m_packets.isEmpty();
}
