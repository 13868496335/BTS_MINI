#include "serial/SerialStorageWorker.h"

#include "common/AppPaths.h"
#include "serial/SerialPacketQueue.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QVariant>
#include <QUuid>

namespace {
QString serialConnectionName()
{
    return QStringLiteral("serial_storage_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
}

bool ensureTable(QSqlDatabase &db)
{
    QSqlQuery query(db);
    return query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS serial_packet ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "direction TEXT NOT NULL,"
        "data BLOB NOT NULL,"
        "data_hex TEXT NOT NULL,"
        "created_at TEXT NOT NULL"
        ")"));
}

QString toHexText(const QByteArray &payload)
{
    return QString::fromLatin1(payload.toHex(' ').toUpper());
}
}

SerialStorageWorker::SerialStorageWorker(SerialPacketQueue &queue, QObject *parent)
    : QThread(parent)
    , m_queue(queue)
{
}

SerialStorageWorker::~SerialStorageWorker()
{
    stop();
    //防止析构死锁/卡死
    //线程因为 bug、死锁、阻塞 I/O 等原因无法退出，wait() 没有超时会永远阻塞，程序无法正常关闭
    //阻塞当前线程，直到目标线程结束，或直到超时时间耗尽（以先到者为准）
    wait(1500);
}

void SerialStorageWorker::stop()
{
    m_stopRequested = true;
}

bool SerialStorageWorker::initializeTable()
{
    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("main_connection"));
    if (!db.isOpen()) {
        return false;
    }
    return ensureTable(db);
}

QList<SerialPacket> SerialStorageWorker::loadRecentPackets(int limit)
{
    QList<SerialPacket> packets;
    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("main_connection"));
    if (!db.isOpen()) {
        return packets;
    }

    ensureTable(db);

    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "SELECT direction, data, created_at FROM serial_packet "
        "ORDER BY id DESC LIMIT :limit"));
    query.bindValue(QStringLiteral(":limit"), limit);
    if (!query.exec()) {
        return packets;
    }

    while (query.next()) {
        SerialPacket packet;
        packet.direction = query.value(0).toString();
        packet.payload = query.value(1).toByteArray();
        packet.timestamp = QDateTime::fromString(query.value(2).toString(), Qt::ISODateWithMs);
        packets.prepend(packet);
    }

    return packets;
}

void SerialStorageWorker::run()
{
    const QString connectionName = serialConnectionName();
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    db.setDatabaseName(AppPaths::databaseFilePath());

    if (!db.open() || !ensureTable(db)) {
        QSqlDatabase::removeDatabase(connectionName);
        return;
    }

    // 独立线程按照用户要求轮询队列；每次只处理一个数据包，避免阻塞串口接收 UI。
    while (!m_stopRequested) {
        SerialPacket packet;
        if (m_queue.tryDequeue(&packet)) {
            insertPacket(connectionName, packet);
            continue;
        }

        QThread::msleep(20);
    }

    db.close();
    db = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName);
}

bool SerialStorageWorker::insertPacket(const QString &connectionName, const SerialPacket &packet)
{
    QSqlQuery query(QSqlDatabase::database(connectionName));
    query.prepare(QStringLiteral(
        "INSERT INTO serial_packet(direction, data, data_hex, created_at) "
        "VALUES(:direction, :data, :data_hex, :created_at)"));
    query.bindValue(QStringLiteral(":direction"), packet.direction);
    query.bindValue(QStringLiteral(":data"), packet.payload);
    query.bindValue(QStringLiteral(":data_hex"), toHexText(packet.payload));
    query.bindValue(QStringLiteral(":created_at"), packet.timestamp.toString(Qt::ISODateWithMs));
    return query.exec();
}
