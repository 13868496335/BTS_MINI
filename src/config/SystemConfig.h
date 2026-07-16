#pragma once

#include <QString>

struct MysqlConfig
{
    QString driver = QStringLiteral("QMYSQL");
    QString host = QStringLiteral("127.0.0.1");
    int port = 3306;
    QString structDatabase = QStringLiteral("bts-struct");
    QString dataDatabase = QStringLiteral("bts-data");
    QString username = QStringLiteral("root");
    QString password = QStringLiteral("123456");
    int poolSize = 8;
};

struct VirtualServerConfig
{
    QString host = QStringLiteral("127.0.0.1");
    int port = 9001;
    int sampleIntervalMs = 1000;
};

struct SystemConfig
{
    MysqlConfig mysql;
    VirtualServerConfig virtualServer;
};

class SystemConfigManager
{
public:
    static SystemConfig load();
    static bool save(const SystemConfig &config);
    static QString configFilePath();
};
