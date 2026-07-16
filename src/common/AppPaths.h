#pragma once

#include <QString>

class AppPaths
{
public:
    static QString executableDirectory();
    static QString projectRootDirectory();
    static QString configFilePath();
    static QString logDirectory();
    static QString dataDirectory();
    static QString databaseFilePath();
};
