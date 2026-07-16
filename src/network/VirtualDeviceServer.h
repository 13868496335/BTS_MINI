#pragma once

#include "domain/Models.h"

#include <QHash>
#include <QMutex>
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThreadPool>
#include <QTimer>

class VirtualDeviceServer : public QObject
{
    Q_OBJECT

public:
    explicit VirtualDeviceServer(QObject *parent = nullptr);
    ~VirtualDeviceServer() override;

    bool start(quint16 port);
    void stop();
    bool isRunning() const;
    void setSampleInterval(int ms);
    int sampleInterval() const;
    void setSamplingEnabled(bool enabled);
    void setTopology(const QString &deviceId, int unitCount, int channelsPerUnit);
    void deliverBatch(const SampleBatch &batch);
    SampleBatch buildUnitBatch(int unitIndex);

public slots:
    void startTest(const QString &deviceId, int unitIndex, int channelIndex);
    void pauseTest(const QString &deviceId, int unitIndex, int channelIndex);
    void resumeTest(const QString &deviceId, int unitIndex, int channelIndex);
    void stopTest(const QString &deviceId, int unitIndex, int channelIndex);

signals:
    void logMessage(const QString &message);

private:
    struct Runtime
    {
        ChannelState state = ChannelState::Waiting;
        int loop = 1;
        int step = 0;
        qint64 runtimeMs = 0;
        qint64 stepElapsedMs = 0;
        QDateTime lastSampleTime;
        double baseVoltage = 3.700;
        double voltage = 3.700;
        double capacity = 0.0;
        double energy = 0.0;
    };

    QString key(const QString &deviceId, int unitIndex, int channelIndex) const;
    void acceptClient();
    void readClientCommand();
    void dispatchUnitTasks();
    ChannelSample buildSampleLocked(const QString &deviceId, int unitIndex, int channelIndex, int intervalMs);

    QTcpServer m_server;
    QList<QTcpSocket *> m_clients;
    QTimer m_timer;
    QThreadPool m_pool;
    mutable QMutex m_runtimeMutex;
    QString m_deviceId = QStringLiteral("R42F-10-103");
    int m_unitCount = 10;
    int m_channelsPerUnit = 8;
    int m_sampleIntervalMs = 1000;
    QHash<QString, Runtime> m_runtime;
};
