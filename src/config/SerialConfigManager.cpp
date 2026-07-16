#include "config/SerialConfigManager.h"

#include "common/AppPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

SerialPortConfig SerialConfigManager::load()
{
    SerialPortConfig config;
    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return config;
    }

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    const QJsonObject root = document.object();
    const QJsonObject serial = root.value(QStringLiteral("serial")).toObject();

    config.portName = serial.value(QStringLiteral("portName")).toString();
    config.baudRate = serial.value(QStringLiteral("baudRate")).toInt(config.baudRate);
    config.hexDisplay = serial.value(QStringLiteral("hexDisplay")).toBool(config.hexDisplay);
    config.sendAsHex = serial.value(QStringLiteral("sendAsHex")).toBool(config.sendAsHex);
    config.autoSend = serial.value(QStringLiteral("autoSend")).toBool(config.autoSend);
    config.autoSendIntervalMs = serial.value(QStringLiteral("autoSendIntervalMs")).toInt(config.autoSendIntervalMs);

    return config;
}

bool SerialConfigManager::save(const SerialPortConfig &config)
{
    QFileInfo fileInfo(configFilePath());
    QDir().mkpath(fileInfo.absolutePath());

    QJsonObject serial;
    serial.insert(QStringLiteral("portName"), config.portName);
    serial.insert(QStringLiteral("baudRate"), config.baudRate);
    serial.insert(QStringLiteral("hexDisplay"), config.hexDisplay);
    serial.insert(QStringLiteral("sendAsHex"), config.sendAsHex);
    serial.insert(QStringLiteral("autoSend"), config.autoSend);
    serial.insert(QStringLiteral("autoSendIntervalMs"), config.autoSendIntervalMs);

    QJsonObject root;
    root.insert(QStringLiteral("serial"), serial);

    QFile file(configFilePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

QString SerialConfigManager::configFilePath()
{
    return AppPaths::configFilePath();
}
