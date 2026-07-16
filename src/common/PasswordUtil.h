#pragma once

#include <QString>

class PasswordUtil
{
public:
    static QString hashPassword(const QString &password);
};
