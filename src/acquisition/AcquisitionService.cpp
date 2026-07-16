#include "acquisition/AcquisitionService.h"

#include "storage/DatabaseManager.h"

#include <QMutexLocker>
#include <QRunnable>

class SampleTask final : public QRunnable
{
public:
    SampleTask(AcquisitionService *service, ChannelSample sample)
        : m_service(service)
        , m_sample(std::move(sample))
    {
    }

    void run() override
    {
        m_service->metaObject()->invokeMethod(m_service, [service = m_service, sample = m_sample] {
            service->processSample(sample);
        }, Qt::DirectConnection);
    }

private:
    AcquisitionService *m_service = nullptr;
    ChannelSample m_sample;
};

AcquisitionService::AcquisitionService(DatabaseManager &database, QObject *parent)
    : QThread(parent)
    , m_database(database)
{
    m_pool.setMaxThreadCount(qMax(2, QThread::idealThreadCount()));
}

AcquisitionService::~AcquisitionService()
{
    stop();
    wait(1500);
    m_pool.waitForDone(1500);
}

void AcquisitionService::enqueueBatch(const SampleBatch &batch)
{
    {
        QMutexLocker locker(&m_mutex);
        m_queue.enqueue(batch);
    }
    m_wait.wakeOne();
}

void AcquisitionService::stop()
{
    {
        QMutexLocker locker(&m_mutex);
        m_stop = true;
    }
    m_wait.wakeAll();
}

void AcquisitionService::run()
{
    while (true) {
        SampleBatch batch;
        {
            QMutexLocker locker(&m_mutex);
            if (m_queue.isEmpty() && !m_stop) {
                m_wait.wait(&m_mutex, 100);
            }
            if (m_stop && m_queue.isEmpty()) {
                break;
            }
            if (m_queue.isEmpty()) {
                continue;
            }
            batch = m_queue.dequeue();
        }

        for (const ChannelSample &sample : batch.channels) {
            m_pool.start(new SampleTask(this, sample));
        }
    }
}

void AcquisitionService::processSample(const ChannelSample &sample)
{
    m_database.insertSample(sample);
    emit channelUpdated(sample);
}
