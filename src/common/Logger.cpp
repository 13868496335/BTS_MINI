#include "common/Logger.h"

#include "common/AppPaths.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>

#include <cstdlib>

/**
 *
 * Unix/Linux/macOS：行尾用单个字符 \n（ASCII 10，换行 LF）
 * Windows：行尾用两个字符 \r\n（回车 CR + 换行 LF）。
 * 如写二进制数据,就不要加 QIODevice::Text 标志，这样就是二进制模式;Qt底层 C 运行库就不会把\n 变成(\r\n)适应跨平台
 *“换行符转换”就是：
    在 Windows 上文本模式（QIODevice::Text）下，写入的 \n 会被自动扩展成 \r\n，读取时反向合并
    而 Linux/macOS 上 \n 就是换行，所以转换等于没发生。这个机制使得‘跨平台代码可以用一个 \n ’搞定所有平台的文本换行
 *
 * 概要：在打开文件选择模式是，如果选了QIODevice::Text，会让换行符\n支持跨平台;win下\n<->\r\n,linux下保持\n即可
 */
namespace {
constexpr qint64 MaxLogBytes = 5 * 1024 * 1024;//在编译期间就能确定,const的升级版 //qint64：保证在所有平台上都是64位整数，而long不保证，只有long在win(4字节)和linux(8字节)平台上不一致
constexpr int MaxLogFiles = 5;
QMutex g_logMutex;

QString logPath()
{
    return QDir(AppPaths::logDirectory()).filePath(QStringLiteral("app.log"));//filePath：就是拼接路径的
}

/**
 * 作用是不是文件大小最大5M一个文件，超了则转移到新的文件里面app.n.log;维持在5个文件，多余的删除
 * @brief rotateIfNeeded
 */
void rotateIfNeeded()
{
    QFile file(logPath());
    if (!file.exists() || file.size() < MaxLogBytes) return;

    QDir dir(AppPaths::logDirectory());
    //维持在5个文件，多余的删除
    const QString oldest = dir.filePath(QStringLiteral("app.%1.log").arg(MaxLogFiles));
    if (QFile::exists(oldest)) QFile::remove(oldest);
    //改名，往后移：app.n.log=>app.n+1.log
    for (int i = MaxLogFiles - 1; i >= 1; --i) {
        const QString from = dir.filePath(QStringLiteral("app.%1.log").arg(i));
        const QString to = dir.filePath(QStringLiteral("app.%1.log").arg(i + 1));
        if (QFile::exists(from)) QFile::rename(from, to);//这个rename好像是原子性的对不对
    }
    QFile::rename(logPath(), dir.filePath(QStringLiteral("app.1.log")));
}

/**
 * QMessageLogContext 本来可以告诉我们日志所在的文件、行号、函数名
 * 如果一个参数在函数里不需要使用，可以不写参数名，只保留类型； 一眼看出“这个参数我用不到”
 * @brief qtMessageHandler
 * @param type
 * @param message
 */
void qtMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &message) //第二个参数是什么情况，直接变量名都不写了
{
    switch (type) {
    case QtDebugMsg:
    case QtInfoMsg:
        Logger::info(message);
        break;
    case QtWarningMsg:
        Logger::warning(message);
        break;
    case QtCriticalMsg://关键消息
        Logger::error(message);
        break;
    case QtFatalMsg://代表不可恢复的致命错误
        Logger::error(QStringLiteral("[FATAL] %1").arg(message));
        abort();//终止程序运行
    }
}
}

void Logger::install()
{
    //把所有 Qt 日志统一重定向到你的 Logger 模块，按你的格式（时间戳 + 级别 + 消息）写进 app.log，而不是打印到标准错误输出或调试器
    qInstallMessageHandler(qtMessageHandler);//程序任何地方用 qDebug()、qWarning()、qCritical()、qFatal() 输出日志，Qt 都会回调你这里的 qtMessageHandler
    info(QStringLiteral("logger installed"));
}

void Logger::info(const QString &message)
{
    write(QStringLiteral("INFO"), message);
}

void Logger::warning(const QString &message)
{
    write(QStringLiteral("WARN"), message);
}

void Logger::error(const QString &message)
{
    write(QStringLiteral("ERROR"), message);
}

void Logger::write(const QString &level, const QString &message)
{
    QMutexLocker locker(&g_logMutex);//加锁，遵循RAII,函数结束后自己释放锁
    rotateIfNeeded();//看日志文件是否需要改名或偏移

    QFile file(logPath());//打开文件准备往里面追加message
    //写日志时打开模式是 WriteOnly | Append | Text，即只写、追加、文本模式（在 Windows 上会做换行符转换，Linux 无影响）
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;//打开模式里带 WriteOnly / Append 时，如果文件不存在就会新建

    QTextStream stream(&file);
    stream << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"))
           << " [" << level << "] " << message << '\n';
}
