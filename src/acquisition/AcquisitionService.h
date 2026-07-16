#pragma once

#include "domain/Models.h"

#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QThread>
#include <QThreadPool>
#include <QWaitCondition>

class DatabaseManager;

class AcquisitionService : public QThread
{
    Q_OBJECT

public:
    explicit AcquisitionService(DatabaseManager &database, QObject *parent = nullptr);
    ~AcquisitionService() override;

    void enqueueBatch(const SampleBatch &batch);
    void stop();
    void processSample(const ChannelSample &sample);

signals:
    void channelUpdated(const ChannelSample &sample);
    void logMessage(const QString &deviceId, const QString &message);

protected:
    void run() override;

    DatabaseManager &m_database;
    QMutex m_mutex;
    QWaitCondition m_wait;
    QQueue<SampleBatch> m_queue;
    bool m_stop = false;
    QThreadPool m_pool;
};
