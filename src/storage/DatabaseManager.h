#pragma once

#include "config/SystemConfig.h"
#include "domain/Models.h"

#include <QAtomicInteger>
#include <QList>
#include <QSqlDatabase>
#include <QString>

class DatabaseManager
{
public:
    explicit DatabaseManager(SystemConfig config = SystemConfigManager::load());
    ~DatabaseManager();

    bool open();
    QString lastError() const;
    QSqlDatabase structDatabase() const;
    const SystemConfig &config() const;

    bool initializeSchema();
    QList<ServerInfo> loadServers() const;
    qint64 addServer(const QString &name, const QString &host, int port, bool enabled = true);
    QList<DeviceInfo> loadDevices() const;
    QList<DeviceInfo> loadDevicesByServer(qint64 serverId) const;
    QList<UnitInfo> loadUnits(const QString &deviceId) const;
    QList<ChannelInfo> loadChannels(const QString &deviceId) const;
    bool addDeviceWithTopology(qint64 serverId,
                               const QString &deviceId,
                               const QString &name,
                               const QString &host,
                               int port,
                               int unitCount,
                               int channelsPerUnit,
                               double maxCurrent);
    bool setDeviceOnline(const QString &deviceId, bool online);

    bool setChannelBarcode(const QString &deviceId, int unitIndex, int channelIndex, const QString &barcode);
    ChannelInfo channelInfo(const QString &deviceId, int unitIndex, int channelIndex) const;
    bool insertSample(const ChannelSample &sample);
    QList<ChannelSample> loadChannelSamples(const QString &deviceId, int unitIndex, int channelIndex, int limit = 1000) const;

    bool createTestRecord(const QString &deviceId, int unitIndex, int channelIndex, const QString &barcode);
    bool updateTestState(const QString &deviceId, int unitIndex, int channelIndex, ChannelState state);
    bool appendDeviceLog(const QString &deviceId, const QString &level, const QString &message);
    QList<QStringList> loadDeviceLogs(int limit = 500) const;

    ChannelColorPolicy loadColorPolicy() const;
    bool saveColorPolicy(const ChannelColorPolicy &policy);

    qint64 takeInsertCount();
    qint64 takeQueryCount();

private:
    QSqlDatabase addConnection(const QString &connectionName, const QString &databaseName = QString()) const;
    bool exec(QSqlDatabase db, const QString &sql) const;
    bool hasColumn(QSqlDatabase db, const QString &tableName, const QString &columnName) const;
    bool ensureColumn(QSqlDatabase db, const QString &tableName, const QString &columnName, const QString &definition) const;
    QString safeTableName(const QString &barcode) const;
    bool ensureBarcodeTable(const QString &tableName) const;
    QString channelTableName(const QString &deviceId, int unitIndex, int channelIndex) const;

    SystemConfig m_config;
    QString m_connectionName = QStringLiteral("struct_main");
    QString m_lastError;
    mutable QAtomicInteger<qint64> m_insertCount = 0;
    mutable QAtomicInteger<qint64> m_queryCount = 0;
};
