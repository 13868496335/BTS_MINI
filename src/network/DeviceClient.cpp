#include "network/DeviceClient.h"

#include "network/Protocol.h"

DeviceClient::DeviceClient(QObject *parent)
    : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected, this, &DeviceClient::connected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &DeviceClient::disconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, &DeviceClient::handleReadyRead);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this] {
        emit errorOccurred(m_socket.errorString());
    });
}

void DeviceClient::connectToDevice(const DeviceInfo &device)
{
    m_socket.abort();
    m_socket.connectToHost(device.host, static_cast<quint16>(device.port));
}

void DeviceClient::disconnectFromDevice()
{
    m_socket.disconnectFromHost();
}

void DeviceClient::sendCommand(const QString &command, const QString &deviceId, int unitIndex, int channelIndex)
{
    if (m_socket.state() == QAbstractSocket::ConnectedState) {
        m_socket.write(Protocol::encodeCommand(command, deviceId, unitIndex, channelIndex));
    }
}

bool DeviceClient::isConnected() const
{
    return m_socket.state() == QAbstractSocket::ConnectedState;
}

void DeviceClient::handleReadyRead()
{
    m_buffer += m_socket.readAll();
    int index = -1;
    while ((index = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(index).trimmed();
        m_buffer.remove(0, index + 1);
        if (line.isEmpty()) continue;

        SampleBatch batch;
        if (Protocol::decodeSampleBatch(line, &batch)) {
            emit sampleBatchReceived(batch);
        }
    }
}
