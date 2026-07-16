#pragma once

#include <QString>

struct SerialPortConfig
{
    QString portName;
    int baudRate = 115200;
    bool hexDisplay = false;
    bool sendAsHex = false;
    bool autoSend = false;
    int autoSendIntervalMs = 1000;
};

class SerialConfigManager
{
public:
    static SerialPortConfig load();
    static bool save(const SerialPortConfig &config);

private:
    static QString configFilePath();
};
