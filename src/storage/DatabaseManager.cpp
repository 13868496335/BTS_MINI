#include "storage/DatabaseManager.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QVariant>
#include <utility>

namespace {
QString quoteDb(QString name)
{
    name.replace(QStringLiteral("`"), QString());
    return QStringLiteral("`%1`").arg(name);
}

QString isoNow()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"));
}

QString stateToDb(ChannelState state)
{
    return channelStateText(state);
}

ChannelState stateFromText(const QString &text)
{
    if (text == QStringLiteral("运行中")) return ChannelState::Running;
    if (text == QStringLiteral("暂停")) return ChannelState::Paused;
    if (text == QStringLiteral("停止")) return ChannelState::Stopped;
    if (text == QStringLiteral("离线")) return ChannelState::Offline;
    return ChannelState::Waiting;
}

QString threadConnectionName(const QString &prefix)
{
    return QStringLiteral("%1_%2").arg(prefix).arg(reinterpret_cast<quintptr>(QThread::currentThread()));
}
}

DatabaseManager::DatabaseManager(SystemConfig config)
    : m_config(std::move(config))
{
}

DatabaseManager::~DatabaseManager()
{
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName);
            db.close();
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool DatabaseManager::open()
{
    if (!QSqlDatabase::drivers().contains(QStringLiteral("QMYSQL"))) {
        m_lastError = QStringLiteral("当前 Qt 环境没有 QMYSQL 驱动，请确认 qsqlmysql.dll 已部署。");
        return false;
    }

    const QString initName = QStringLiteral("server_init");
    {
        QSqlDatabase serverDb = addConnection(initName);
        if (!serverDb.open()) {
            m_lastError = serverDb.lastError().text();
            return false;
        }
        if (!exec(serverDb, QStringLiteral("CREATE DATABASE IF NOT EXISTS %1 DEFAULT CHARACTER SET utf8 COLLATE utf8_general_ci").arg(quoteDb(m_config.mysql.structDatabase)))
            || !exec(serverDb, QStringLiteral("CREATE DATABASE IF NOT EXISTS %1 DEFAULT CHARACTER SET utf8 COLLATE utf8_general_ci").arg(quoteDb(m_config.mysql.dataDatabase)))) {
            serverDb.close();
            return false;
        }
        serverDb.close();
    }
    QSqlDatabase::removeDatabase(initName);

    QSqlDatabase db = addConnection(m_connectionName, m_config.mysql.structDatabase);
    if (!db.open()) {
        m_lastError = db.lastError().text();
        return false;
    }

    return initializeSchema();
}

QString DatabaseManager::lastError() const
{
    return m_lastError;
}

QSqlDatabase DatabaseManager::structDatabase() const
{
    return QSqlDatabase::database(m_connectionName);
}

const SystemConfig &DatabaseManager::config() const
{
    return m_config;
}

bool DatabaseManager::initializeSchema()
{
    QSqlDatabase db = structDatabase();
    const QStringList sqls{
        QStringLiteral("CREATE TABLE IF NOT EXISTS user (id BIGINT PRIMARY KEY AUTO_INCREMENT, username VARCHAR(64) NOT NULL UNIQUE, password_hash VARCHAR(128) NOT NULL, created_at DATETIME(3) NOT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS server (id BIGINT PRIMARY KEY AUTO_INCREMENT, name VARCHAR(128) NOT NULL, host VARCHAR(64) NOT NULL, port INT NOT NULL, enabled TINYINT NOT NULL DEFAULT 1, created_at DATETIME(3) NOT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS device (id BIGINT PRIMARY KEY AUTO_INCREMENT, server_id BIGINT NULL, device_id VARCHAR(64) NOT NULL UNIQUE, name VARCHAR(128) NOT NULL, host VARCHAR(64) NOT NULL, port INT NOT NULL, unit_count INT NOT NULL DEFAULT 10, channels_per_unit INT NOT NULL DEFAULT 8, max_current DOUBLE NOT NULL DEFAULT 30, online TINYINT NOT NULL DEFAULT 0, created_at DATETIME(3) NOT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS unit (id BIGINT PRIMARY KEY AUTO_INCREMENT, device_id VARCHAR(64) NOT NULL, unit_index INT NOT NULL, name VARCHAR(128) NOT NULL, UNIQUE KEY uk_unit(device_id, unit_index)) ENGINE=InnoDB DEFAULT CHARSET=utf8"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS channel (id BIGINT PRIMARY KEY AUTO_INCREMENT, device_id VARCHAR(64) NOT NULL, unit_index INT NOT NULL, channel_index INT NOT NULL, barcode VARCHAR(128), table_name VARCHAR(160), state VARCHAR(25) NOT NULL DEFAULT '待测', UNIQUE KEY uk_channel(device_id, unit_index, channel_index)) ENGINE=InnoDB DEFAULT CHARSET=utf8"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS test_record (id BIGINT PRIMARY KEY AUTO_INCREMENT, device_id VARCHAR(64) NOT NULL, unit_index INT NOT NULL, channel_index INT NOT NULL, barcode VARCHAR(128), barcode_table_name VARCHAR(160), flow_name VARCHAR(128), state VARCHAR(25) NOT NULL, start_time DATETIME(3) NOT NULL, end_time DATETIME(3) NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS device_log (id BIGINT PRIMARY KEY AUTO_INCREMENT, device_id VARCHAR(64), level VARCHAR(20) NOT NULL, message VARCHAR(512) NOT NULL, created_at DATETIME(3) NOT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS system_setting (setting_key VARCHAR(128) PRIMARY KEY, setting_value TEXT NOT NULL, updated_at DATETIME(3) NOT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8")
    };

    for (const QString &sql : sqls) {
        if (!exec(db, sql)) return false;
    }

    ensureColumn(db, QStringLiteral("device"), QStringLiteral("server_id"), QStringLiteral("BIGINT NULL"));
    ensureColumn(db, QStringLiteral("device"), QStringLiteral("unit_count"), QStringLiteral("INT NOT NULL DEFAULT 10"));
    ensureColumn(db, QStringLiteral("device"), QStringLiteral("channels_per_unit"), QStringLiteral("INT NOT NULL DEFAULT 8"));
    ensureColumn(db, QStringLiteral("device"), QStringLiteral("max_current"), QStringLiteral("DOUBLE NOT NULL DEFAULT 30"));
    return ensureBarcodeTable(QStringLiteral("test_barcode_default"));
}

QList<ServerInfo> DatabaseManager::loadServers() const
{
    QList<ServerInfo> servers;
    QSqlQuery query(structDatabase());
    query.exec(QStringLiteral("SELECT id, name, host, port, enabled, created_at FROM server ORDER BY id"));
    while (query.next()) {
        ServerInfo item;
        item.id = query.value(0).toLongLong();
        item.name = query.value(1).toString();
        item.host = query.value(2).toString();
        item.port = query.value(3).toInt();
        item.enabled = query.value(4).toInt() != 0;
        item.createdAt = QDateTime::fromString(query.value(5).toString(), QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"));
        servers.append(item);
    }
    m_queryCount.ref();
    return servers;
}

qint64 DatabaseManager::addServer(const QString &name, const QString &host, int port, bool enabled)
{
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("INSERT INTO server(name, host, port, enabled, created_at) VALUES(:name, :host, :port, :enabled, :created_at)"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":host"), host);
    query.bindValue(QStringLiteral(":port"), port);
    query.bindValue(QStringLiteral(":enabled"), enabled ? 1 : 0);
    query.bindValue(QStringLiteral(":created_at"), isoNow());
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return 0;
    }
    m_insertCount.ref();
    return query.lastInsertId().toLongLong();
}

QList<DeviceInfo> DatabaseManager::loadDevices() const
{
    QList<DeviceInfo> devices;
    QSqlQuery query(structDatabase());
    query.exec(QStringLiteral("SELECT id, server_id, device_id, name, host, port, unit_count, channels_per_unit, max_current, online FROM device ORDER BY id"));
    while (query.next()) {
        DeviceInfo item;
        item.id = query.value(0).toLongLong();
        item.serverId = query.value(1).toLongLong();
        item.deviceId = query.value(2).toString();
        item.name = query.value(3).toString();
        item.host = query.value(4).toString();
        item.port = query.value(5).toInt();
        item.unitCount = query.value(6).toInt();
        item.channelsPerUnit = query.value(7).toInt();
        item.maxCurrent = query.value(8).toDouble();
        item.online = query.value(9).toInt() != 0;
        devices.append(item);
    }
    m_queryCount.ref();
    return devices;
}

QList<DeviceInfo> DatabaseManager::loadDevicesByServer(qint64 serverId) const
{
    QList<DeviceInfo> devices;
    for (const DeviceInfo &device : loadDevices()) {
        if (device.serverId == serverId) devices.append(device);
    }
    return devices;
}

QList<UnitInfo> DatabaseManager::loadUnits(const QString &deviceId) const
{
    QList<UnitInfo> units;
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("SELECT id, device_id, unit_index, name FROM unit WHERE device_id=:device_id ORDER BY unit_index"));
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.exec();
    while (query.next()) {
        UnitInfo item;
        item.id = query.value(0).toLongLong();
        item.deviceId = query.value(1).toString();
        item.unitIndex = query.value(2).toInt();
        item.name = query.value(3).toString();
        units.append(item);
    }
    m_queryCount.ref();
    return units;
}

QList<ChannelInfo> DatabaseManager::loadChannels(const QString &deviceId) const
{
    QList<ChannelInfo> channels;
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("SELECT id, device_id, unit_index, channel_index, barcode, table_name, state FROM channel WHERE device_id=:device_id ORDER BY unit_index, channel_index"));
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.exec();
    while (query.next()) {
        ChannelInfo item;
        item.id = query.value(0).toLongLong();
        item.deviceId = query.value(1).toString();
        item.unitIndex = query.value(2).toInt();
        item.channelIndex = query.value(3).toInt();
        item.barcode = query.value(4).toString();
        item.tableName = query.value(5).toString();
        item.state = stateFromText(query.value(6).toString());
        channels.append(item);
    }
    m_queryCount.ref();
    return channels;
}

bool DatabaseManager::addDeviceWithTopology(qint64 serverId,
                                            const QString &deviceId,
                                            const QString &name,
                                            const QString &host,
                                            int port,
                                            int unitCount,
                                            int channelsPerUnit,
                                            double maxCurrent)
{
    QSqlDatabase db = structDatabase();
    if (!db.transaction()) return false;

    QSqlQuery device(db);
    device.prepare(QStringLiteral("INSERT INTO device(server_id, device_id, name, host, port, unit_count, channels_per_unit, max_current, online, created_at) VALUES(:server_id, :device_id, :name, :host, :port, :unit_count, :channels_per_unit, :max_current, 0, :created_at)"));
    device.bindValue(QStringLiteral(":server_id"), serverId);
    device.bindValue(QStringLiteral(":device_id"), deviceId);
    device.bindValue(QStringLiteral(":name"), name);
    device.bindValue(QStringLiteral(":host"), host);
    device.bindValue(QStringLiteral(":port"), port);
    device.bindValue(QStringLiteral(":unit_count"), unitCount);
    device.bindValue(QStringLiteral(":channels_per_unit"), channelsPerUnit);
    device.bindValue(QStringLiteral(":max_current"), maxCurrent);
    device.bindValue(QStringLiteral(":created_at"), isoNow());
    if (!device.exec()) { m_lastError = device.lastError().text(); db.rollback(); return false; }

    for (int unit = 1; unit <= unitCount; ++unit) {
        QSqlQuery uq(db);
        uq.prepare(QStringLiteral("INSERT INTO unit(device_id, unit_index, name) VALUES(:device_id, :unit_index, :name)"));
        uq.bindValue(QStringLiteral(":device_id"), deviceId);
        uq.bindValue(QStringLiteral(":unit_index"), unit);
        uq.bindValue(QStringLiteral(":name"), QStringLiteral("单元 %1").arg(unit));
        if (!uq.exec()) { m_lastError = uq.lastError().text(); db.rollback(); return false; }

        for (int ch = 1; ch <= channelsPerUnit; ++ch) {
            QSqlQuery cq(db);
            cq.prepare(QStringLiteral("INSERT INTO channel(device_id, unit_index, channel_index, barcode, table_name, state) VALUES(:device_id, :unit_index, :channel_index, '', 'test_barcode_default', '待测')"));
            cq.bindValue(QStringLiteral(":device_id"), deviceId);
            cq.bindValue(QStringLiteral(":unit_index"), unit);
            cq.bindValue(QStringLiteral(":channel_index"), ch);
            if (!cq.exec()) { m_lastError = cq.lastError().text(); db.rollback(); return false; }
        }
    }

    if (!db.commit()) return false;
    m_insertCount.fetchAndAddRelaxed(1 + unitCount + unitCount * channelsPerUnit);
    return true;
}

bool DatabaseManager::setDeviceOnline(const QString &deviceId, bool online)
{
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("UPDATE device SET online=:online WHERE device_id=:device_id"));
    query.bindValue(QStringLiteral(":online"), online ? 1 : 0);
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    const bool ok = query.exec();
    if (ok) m_insertCount.ref();
    return ok;
}

bool DatabaseManager::setChannelBarcode(const QString &deviceId, int unitIndex, int channelIndex, const QString &barcode)
{
    const QString tableName = barcode.trimmed().isEmpty() ? QStringLiteral("test_barcode_default") : safeTableName(barcode);
    if (!ensureBarcodeTable(tableName)) return false;

    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("UPDATE channel SET barcode=:barcode, table_name=:table_name WHERE device_id=:device_id AND unit_index=:unit_index AND channel_index=:channel_index"));
    query.bindValue(QStringLiteral(":barcode"), barcode.trimmed());
    query.bindValue(QStringLiteral(":table_name"), tableName);
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.bindValue(QStringLiteral(":unit_index"), unitIndex);
    query.bindValue(QStringLiteral(":channel_index"), channelIndex);
    const bool ok = query.exec();
    if (ok) m_insertCount.ref();
    return ok;
}

ChannelInfo DatabaseManager::channelInfo(const QString &deviceId, int unitIndex, int channelIndex) const
{
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("SELECT id, barcode, table_name, state FROM channel WHERE device_id=:device_id AND unit_index=:unit_index AND channel_index=:channel_index"));
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.bindValue(QStringLiteral(":unit_index"), unitIndex);
    query.bindValue(QStringLiteral(":channel_index"), channelIndex);
    ChannelInfo info;
    info.deviceId = deviceId;
    info.unitIndex = unitIndex;
    info.channelIndex = channelIndex;
    info.tableName = QStringLiteral("test_barcode_default");
    if (query.exec() && query.next()) {
        info.id = query.value(0).toLongLong();
        info.barcode = query.value(1).toString();
        info.tableName = query.value(2).toString().isEmpty() ? QStringLiteral("test_barcode_default") : query.value(2).toString();
        info.state = stateFromText(query.value(3).toString());
    }
    m_queryCount.ref();
    return info;
}

bool DatabaseManager::insertSample(const ChannelSample &sample)
{
    const QString tableName = channelTableName(sample.deviceId, sample.unitIndex, sample.channelIndex);
    if (!ensureBarcodeTable(tableName)) return false;

    QSqlDatabase db = addConnection(threadConnectionName(QStringLiteral("data_insert")), m_config.mysql.dataDatabase);
    if (!db.isOpen() && !db.open()) return false;

    QSqlQuery query(db);
    query.prepare(QStringLiteral("INSERT INTO `%1`(CHANNELINDEX, WORKMODE, STATE, STEPINDEX, LOOPINDEX, EXECUTEINDEX, VOLTAGE, PWVOLTAGE, BKVOLTAGE, CURRENT, CAPACITY, ENERGY, ACCUMULATECAPACITY, ACCUMULATEENERGY, TEMP, AUXTEMP, PICKUPTIME, RUNTIME, STEPRUNTIME, DATAFLAG, OFFLINE, CDLOOPINDEX, DCLOOPINDEX, INNERLOOPINDEX, INNERSTEPINDEX, INNERWORKMODE, PROCEDURE_ID, TESTTABLE_ID) VALUES(:ch, :work, :state, :step, :loop, :exec, :voltage, :pw, :bk, :current, :capacity, :energy, :acc_capacity, :acc_energy, :temp, '', :pickup, :runtime, :step_runtime, '', 0, 0, 0, 0, 0, '', 1, 1)").arg(tableName));
    query.bindValue(QStringLiteral(":ch"), (sample.unitIndex - 1) * 1000 + sample.channelIndex);
    query.bindValue(QStringLiteral(":work"), sample.workMode);
    query.bindValue(QStringLiteral(":state"), stateToDb(sample.state));
    query.bindValue(QStringLiteral(":step"), sample.stepIndex);
    query.bindValue(QStringLiteral(":loop"), sample.loopIndex);
    query.bindValue(QStringLiteral(":exec"), sample.executeIndex);
    query.bindValue(QStringLiteral(":voltage"), sample.voltage);
    query.bindValue(QStringLiteral(":pw"), sample.voltage);
    query.bindValue(QStringLiteral(":bk"), 0.0);
    query.bindValue(QStringLiteral(":current"), sample.current);
    query.bindValue(QStringLiteral(":capacity"), sample.capacity);
    query.bindValue(QStringLiteral(":energy"), sample.energy);
    query.bindValue(QStringLiteral(":acc_capacity"), sample.capacity);
    query.bindValue(QStringLiteral(":acc_energy"), sample.energy);
    query.bindValue(QStringLiteral(":temp"), sample.temp);
    query.bindValue(QStringLiteral(":pickup"), sample.pickupTime.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz")));
    query.bindValue(QStringLiteral(":runtime"), sample.runtime);
    query.bindValue(QStringLiteral(":step_runtime"), sample.stepRuntime);
    const bool ok = query.exec();
    if (ok) m_insertCount.ref();
    else m_lastError = query.lastError().text();
    return ok;
}

QList<ChannelSample> DatabaseManager::loadChannelSamples(const QString &deviceId, int unitIndex, int channelIndex, int limit) const
{
    QList<ChannelSample> rows;
    const QString tableName = channelTableName(deviceId, unitIndex, channelIndex);
    QSqlDatabase db = addConnection(threadConnectionName(QStringLiteral("data_query")), m_config.mysql.dataDatabase);
    if (!db.isOpen() && !db.open()) return rows;

    QSqlQuery query(db);
    query.prepare(QStringLiteral("SELECT * FROM (SELECT WORKMODE, STATE, STEPINDEX, LOOPINDEX, EXECUTEINDEX, VOLTAGE, CURRENT, CAPACITY, ENERGY, TEMP, PICKUPTIME, RUNTIME, STEPRUNTIME, ID FROM `%1` WHERE CHANNELINDEX=:ch ORDER BY ID DESC LIMIT :limit) t ORDER BY ID ASC").arg(tableName));
    query.bindValue(QStringLiteral(":ch"), (unitIndex - 1) * 1000 + channelIndex);
    query.bindValue(QStringLiteral(":limit"), limit);
    if (query.exec()) {
        while (query.next()) {
            ChannelSample sample;
            sample.deviceId = deviceId;
            sample.unitIndex = unitIndex;
            sample.channelIndex = channelIndex;
            sample.workMode = query.value(0).toString();
            sample.state = stateFromText(query.value(1).toString());
            sample.stepIndex = query.value(2).toInt();
            sample.loopIndex = query.value(3).toInt();
            sample.executeIndex = query.value(4).toInt();
            sample.voltage = query.value(5).toDouble();
            sample.current = query.value(6).toDouble();
            sample.capacity = query.value(7).toDouble();
            sample.energy = query.value(8).toDouble();
            sample.temp = query.value(9).toDouble();
            sample.pickupTime = QDateTime::fromString(query.value(10).toString(), QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"));
            sample.runtime = query.value(11).toLongLong();
            sample.stepRuntime = query.value(12).toLongLong();
            rows.append(sample);
        }
    }
    m_queryCount.ref();
    return rows;
}

bool DatabaseManager::createTestRecord(const QString &deviceId, int unitIndex, int channelIndex, const QString &barcode)
{
    const QString tableName = barcode.trimmed().isEmpty() ? channelTableName(deviceId, unitIndex, channelIndex) : safeTableName(barcode);
    ensureBarcodeTable(tableName);
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("INSERT INTO test_record(device_id, unit_index, channel_index, barcode, barcode_table_name, flow_name, state, start_time) VALUES(:device_id, :unit, :ch, :barcode, :table, '搁置+CC+搁置+DC+搁置', '运行中', :start)"));
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.bindValue(QStringLiteral(":unit"), unitIndex);
    query.bindValue(QStringLiteral(":ch"), channelIndex);
    query.bindValue(QStringLiteral(":barcode"), barcode);
    query.bindValue(QStringLiteral(":table"), tableName);
    query.bindValue(QStringLiteral(":start"), isoNow());
    const bool ok = query.exec() && updateTestState(deviceId, unitIndex, channelIndex, ChannelState::Running);
    if (ok) m_insertCount.ref();
    return ok;
}

bool DatabaseManager::updateTestState(const QString &deviceId, int unitIndex, int channelIndex, ChannelState state)
{
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("UPDATE channel SET state=:state WHERE device_id=:device_id AND unit_index=:unit AND channel_index=:ch"));
    query.bindValue(QStringLiteral(":state"), stateToDb(state));
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.bindValue(QStringLiteral(":unit"), unitIndex);
    query.bindValue(QStringLiteral(":ch"), channelIndex);
    const bool ok = query.exec();
    if (ok) m_insertCount.ref();
    return ok;
}

bool DatabaseManager::appendDeviceLog(const QString &deviceId, const QString &level, const QString &message)
{
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("INSERT INTO device_log(device_id, level, message, created_at) VALUES(:device_id, :level, :message, :created_at)"));
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.bindValue(QStringLiteral(":level"), level);
    query.bindValue(QStringLiteral(":message"), message);
    query.bindValue(QStringLiteral(":created_at"), isoNow());
    const bool ok = query.exec();
    if (ok) m_insertCount.ref();
    return ok;
}

QList<QStringList> DatabaseManager::loadDeviceLogs(int limit) const
{
    QList<QStringList> rows;
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("SELECT created_at, device_id, level, message FROM device_log ORDER BY id DESC LIMIT :limit"));
    query.bindValue(QStringLiteral(":limit"), limit);
    if (query.exec()) {
        while (query.next()) {
            rows.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toString(), query.value(3).toString()});
        }
    }
    m_queryCount.ref();
    return rows;
}

ChannelColorPolicy DatabaseManager::loadColorPolicy() const
{
    ChannelColorPolicy policy;
    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("SELECT setting_value FROM system_setting WHERE setting_key='channel_color_policy'"));
    if (query.exec() && query.next()) {
        const QJsonObject obj = QJsonDocument::fromJson(query.value(0).toByteArray()).object();
        policy.waiting = obj.value(QStringLiteral("waiting")).toString(policy.waiting);
        policy.rest = obj.value(QStringLiteral("rest")).toString(policy.rest);
        policy.cc = obj.value(QStringLiteral("cc")).toString(policy.cc);
        policy.dc = obj.value(QStringLiteral("dc")).toString(policy.dc);
        policy.paused = obj.value(QStringLiteral("paused")).toString(policy.paused);
        policy.stopped = obj.value(QStringLiteral("stopped")).toString(policy.stopped);
        policy.offline = obj.value(QStringLiteral("offline")).toString(policy.offline);
        policy.selectedBorder = obj.value(QStringLiteral("selectedBorder")).toString(policy.selectedBorder);
    }
    return policy;
}

bool DatabaseManager::saveColorPolicy(const ChannelColorPolicy &policy)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("waiting"), policy.waiting);
    obj.insert(QStringLiteral("rest"), policy.rest);
    obj.insert(QStringLiteral("cc"), policy.cc);
    obj.insert(QStringLiteral("dc"), policy.dc);
    obj.insert(QStringLiteral("paused"), policy.paused);
    obj.insert(QStringLiteral("stopped"), policy.stopped);
    obj.insert(QStringLiteral("offline"), policy.offline);
    obj.insert(QStringLiteral("selectedBorder"), policy.selectedBorder);

    QSqlQuery query(structDatabase());
    query.prepare(QStringLiteral("REPLACE INTO system_setting(setting_key, setting_value, updated_at) VALUES('channel_color_policy', :value, :updated_at)"));
    query.bindValue(QStringLiteral(":value"), QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
    query.bindValue(QStringLiteral(":updated_at"), isoNow());
    return query.exec();
}

qint64 DatabaseManager::takeInsertCount()
{
    return m_insertCount.fetchAndStoreRelaxed(0);
}

qint64 DatabaseManager::takeQueryCount()
{
    return m_queryCount.fetchAndStoreRelaxed(0);
}

QSqlDatabase DatabaseManager::addConnection(const QString &connectionName, const QString &databaseName) const
{
    if (QSqlDatabase::contains(connectionName)) {
        return QSqlDatabase::database(connectionName);
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(m_config.mysql.driver, connectionName);
    db.setHostName(m_config.mysql.host);
    db.setPort(m_config.mysql.port);
    db.setUserName(m_config.mysql.username);
    db.setPassword(m_config.mysql.password);
    if (!databaseName.isEmpty()) db.setDatabaseName(databaseName);
    return db;
}

bool DatabaseManager::exec(QSqlDatabase db, const QString &sql) const
{
    QSqlQuery query(db);
    const bool ok = query.exec(sql);
    //const 成员函数里，this 是 const 指针，所有非 mutable 成员都是只读的。
    //用 const_cast 能强行绕过，但破坏了 const 契约，不可取。
    //用 const_cast 把 this 的 const 属性强制去掉了，得到一个普通的 DatabaseManager*。然后再通过这个非 const 指针去修改 m_lastError，绕过了编译器的检查
    if (!ok) const_cast<DatabaseManager *>(this)->m_lastError = query.lastError().text();
    return ok;
}

bool DatabaseManager::hasColumn(QSqlDatabase db, const QString &tableName, const QString &columnName) const
{
    QSqlQuery query(db);
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA=:schema AND TABLE_NAME=:table AND COLUMN_NAME=:column"));
    query.bindValue(QStringLiteral(":schema"), m_config.mysql.structDatabase);
    query.bindValue(QStringLiteral(":table"), tableName);
    query.bindValue(QStringLiteral(":column"), columnName);
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

bool DatabaseManager::ensureColumn(QSqlDatabase db, const QString &tableName, const QString &columnName, const QString &definition) const
{
    if (hasColumn(db, tableName, columnName)) return true;
    return exec(db, QStringLiteral("ALTER TABLE `%1` ADD COLUMN `%2` %3").arg(tableName, columnName, definition));
}

QString DatabaseManager::safeTableName(const QString &barcode) const
{
    QString table = barcode.trimmed();
    table.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")), QStringLiteral("_"));
    if (table.isEmpty()) table = QStringLiteral("test_barcode_default");
    if (table.at(0).isDigit()) table.prepend(QStringLiteral("bc_"));
    return table.left(120);
}

bool DatabaseManager::ensureBarcodeTable(const QString &tableName) const
{
    QSqlDatabase db = addConnection(threadConnectionName(QStringLiteral("data_schema")), m_config.mysql.dataDatabase);
    if (!db.isOpen() && !db.open()) return false;
    const QString sql = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS `%1` ("
        "ID bigint(255) NOT NULL AUTO_INCREMENT,"
        "CHANNELINDEX int(10) NOT NULL,"
        "WORKMODE varchar(20) NULL DEFAULT NULL,"
        "STATE varchar(25) NOT NULL,"
        "STEPINDEX int(10) NULL DEFAULT NULL,"
        "LOOPINDEX int(10) NULL DEFAULT NULL,"
        "EXECUTEINDEX int(10) NULL DEFAULT NULL,"
        "VOLTAGE double(20,3) NULL DEFAULT NULL,"
        "PWVOLTAGE double(20,3) NULL DEFAULT NULL,"
        "BKVOLTAGE double(20,3) NULL DEFAULT NULL,"
        "CURRENT double(20,3) NULL DEFAULT NULL,"
        "CAPACITY double(20,3) NULL DEFAULT NULL,"
        "ENERGY double(20,3) NULL DEFAULT NULL,"
        "ACCUMULATECAPACITY double(20,3) NULL DEFAULT NULL,"
        "ACCUMULATEENERGY double(20,3) NULL DEFAULT NULL,"
        "TEMP double(20,3) NULL DEFAULT NULL,"
        "AUXTEMP varchar(120) NULL DEFAULT NULL,"
        "PICKUPTIME timestamp(3) NULL DEFAULT NULL,"
        "RUNTIME bigint(255) NOT NULL,"
        "STEPRUNTIME bigint(255) NOT NULL,"
        "DATAFLAG varchar(20) NULL DEFAULT NULL,"
        "OFFLINE bit(1) NULL DEFAULT NULL,"
        "CDLOOPINDEX int(10) NULL DEFAULT NULL,"
        "DCLOOPINDEX int(10) NULL DEFAULT NULL,"
        "INNERLOOPINDEX int(10) NULL DEFAULT NULL,"
        "INNERSTEPINDEX int(10) NULL DEFAULT NULL,"
        "INNERWORKMODE varchar(20) NULL DEFAULT NULL,"
        "PROCEDURE_ID int(10) NOT NULL,"
        "TESTTABLE_ID bigint(20) NOT NULL,"
        "PRIMARY KEY (ID),"
        "INDEX idx_testtable_pickup(TESTTABLE_ID, PICKUPTIME),"
        "INDEX idx_procedure_id(PROCEDURE_ID),"
        "INDEX idx_loop_step(LOOPINDEX, STEPINDEX)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8 ROW_FORMAT=Dynamic").arg(tableName);
    return exec(db, sql);
}

QString DatabaseManager::channelTableName(const QString &deviceId, int unitIndex, int channelIndex) const
{
    QSqlDatabase db = addConnection(threadConnectionName(QStringLiteral("struct_query")), m_config.mysql.structDatabase);
    if (!db.isOpen() && !db.open()) return QStringLiteral("test_barcode_default");

    QSqlQuery query(db);
    query.prepare(QStringLiteral("SELECT table_name FROM channel WHERE device_id=:device_id AND unit_index=:unit AND channel_index=:ch"));
    query.bindValue(QStringLiteral(":device_id"), deviceId);
    query.bindValue(QStringLiteral(":unit"), unitIndex);
    query.bindValue(QStringLiteral(":ch"), channelIndex);
    if (query.exec() && query.next() && !query.value(0).toString().isEmpty()) {
        return query.value(0).toString();
    }
    return QStringLiteral("test_barcode_default");
}
