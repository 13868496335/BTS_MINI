#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

struct SerialPacket
{
    QString direction;
    QByteArray payload;
    QDateTime timestamp = QDateTime::currentDateTime();
};
