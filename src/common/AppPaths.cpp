#include "common/AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

QString AppPaths::executableDirectory()
{
    if (QCoreApplication::instance()) {
        return QCoreApplication::applicationDirPath();
    }

#ifdef Q_OS_WIN
    //wchar_t 是 Windows 下用来调用 Unicode API 的标准字符类型，QString 能直接与它互转
    wchar_t buffer[MAX_PATH] = {};
    //如果还没跑起来（比如程序启动早期想写日志），在 Windows 上可以用 Win32 API GetModuleFileNameW(NULL, ...) 拿全路径，再取目录部分
    const DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (len > 0) {
        return QFileInfo(QString::fromWCharArray(buffer, static_cast<int>(len))).absolutePath();
    }
#endif

    return QDir::currentPath();
}

QString AppPaths::projectRootDirectory()
{
    const QStringList starts{executableDirectory(), QDir::currentPath()};
    for (const QString &start : starts) {
        QDir dir(start);
        while (!dir.isRoot()) {
            if (dir.exists(QStringLiteral("CMakeLists.txt"))) {
                return dir.absolutePath();
            }
            dir.cdUp();
        }
    }

    // Release package has no CMakeLists.txt. In that case the exe directory is the deployment root.
    return executableDirectory();
}

QString AppPaths::configFilePath()
{
    const QString exeConfig = QDir(executableDirectory()).filePath(QStringLiteral("config/cfg.json"));
    if (QFileInfo::exists(exeConfig)) {
        return exeConfig;
    }
    return QDir(projectRootDirectory()).filePath(QStringLiteral("config/cfg.json"));
}

QString AppPaths::logDirectory()
{
    QDir exeDir(executableDirectory());//exe可执行文件所在目录
    if (exeDir.exists(QStringLiteral("config")) || !QFileInfo::exists(QDir(projectRootDirectory()).filePath(QStringLiteral("CMakeLists.txt")))) {
        exeDir.mkpath(QStringLiteral("log"));
        return exeDir.filePath(QStringLiteral("log"));
    }

    QDir root(projectRootDirectory());
    root.mkpath(QStringLiteral("log"));
    return root.filePath(QStringLiteral("log"));//filePath：路径拼接函数，不区分文件还是文件夹
}

QString AppPaths::dataDirectory()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (path.isEmpty()) {
        path = QDir(executableDirectory()).filePath(QStringLiteral("data"));
    }
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }
    return path;
}

QString AppPaths::databaseFilePath()
{
    return QDir(projectRootDirectory()).filePath(QStringLiteral("industrial_test_tool.db"));
}
