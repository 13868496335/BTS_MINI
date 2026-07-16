#pragma once

#include "domain/Models.h"

#include <QObject>
#include <QTcpSocket>

class DeviceClient : public QObject
{
    Q_OBJECT

public:
    explicit DeviceClient(QObject *parent = nullptr);

    void connectToDevice(const DeviceInfo &device);
    void disconnectFromDevice();
    void sendCommand(const QString &command, const QString &deviceId, int unitIndex, int channelIndex);
    bool isConnected() const;

signals:
    void connected();
    void disconnected();
    void sampleBatchReceived(const SampleBatch &batch);
    void errorOccurred(const QString &message);

private:
    void handleReadyRead();

    QTcpSocket m_socket;
    QByteArray m_buffer;
};
