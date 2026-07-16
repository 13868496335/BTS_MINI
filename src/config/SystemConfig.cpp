#include "config/SystemConfig.h"

#include "common/AppPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

SystemConfig SystemConfigManager::load()
{
    SystemConfig config;
    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        save(config);
        return config;
    }

    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonObject mysql = root.value(QStringLiteral("mysql")).toObject();
    config.mysql.driver = mysql.value(QStringLiteral("driver")).toString(config.mysql.driver);
    config.mysql.host = mysql.value(QStringLiteral("host")).toString(config.mysql.host);
    config.mysql.port = mysql.value(QStringLiteral("port")).toInt(config.mysql.port);
    config.mysql.structDatabase = mysql.value(QStringLiteral("structDatabase")).toString(config.mysql.structDatabase);
    config.mysql.dataDatabase = mysql.value(QStringLiteral("dataDatabase")).toString(config.mysql.dataDatabase);
    config.mysql.username = mysql.value(QStringLiteral("username")).toString(config.mysql.username);
    config.mysql.password = mysql.value(QStringLiteral("password")).toString(config.mysql.password);
    config.mysql.poolSize = mysql.value(QStringLiteral("poolSize")).toInt(config.mysql.poolSize);

    const QJsonObject server = root.value(QStringLiteral("virtualServer")).toObject();
    config.virtualServer.host = server.value(QStringLiteral("host")).toString(config.virtualServer.host);
    config.virtualServer.port = server.value(QStringLiteral("port")).toInt(config.virtualServer.port);
    config.virtualServer.sampleIntervalMs = server.value(QStringLiteral("sampleIntervalMs")).toInt(config.virtualServer.sampleIntervalMs);
    return config;
}

bool SystemConfigManager::save(const SystemConfig &config)
{
    QFileInfo fileInfo(configFilePath());
    QDir().mkpath(fileInfo.absolutePath());

    QJsonObject mysql;
    mysql.insert(QStringLiteral("driver"), config.mysql.driver);
    mysql.insert(QStringLiteral("host"), config.mysql.host);
    mysql.insert(QStringLiteral("port"), config.mysql.port);
    mysql.insert(QStringLiteral("structDatabase"), config.mysql.structDatabase);
    mysql.insert(QStringLiteral("dataDatabase"), config.mysql.dataDatabase);
    mysql.insert(QStringLiteral("username"), config.mysql.username);
    mysql.insert(QStringLiteral("password"), config.mysql.password);
    mysql.insert(QStringLiteral("poolSize"), config.mysql.poolSize);

    QJsonObject server;
    server.insert(QStringLiteral("host"), config.virtualServer.host);
    server.insert(QStringLiteral("port"), config.virtualServer.port);
    server.insert(QStringLiteral("sampleIntervalMs"), config.virtualServer.sampleIntervalMs);

    QJsonObject rootObject;
    rootObject.insert(QStringLiteral("mysql"), mysql);
    rootObject.insert(QStringLiteral("virtualServer"), server);

    QFile file(configFilePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {//这个
        return false;
    }
    file.write(QJsonDocument(rootObject).toJson(QJsonDocument::Indented));
    return true;
}

QString SystemConfigManager::configFilePath()
{
    return AppPaths::configFilePath();
}
