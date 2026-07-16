#include "auth/UserRepository.h"

#include "common/PasswordUtil.h"
#include "storage/DatabaseManager.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QObject>
#include <QVariant>

UserRepository::UserRepository(DatabaseManager &databaseManager)
    : m_databaseManager(databaseManager)
{
}

bool UserRepository::initialize()
{
    //ensure:确保
    return ensureDefaultRootUser();
}

bool UserRepository::createUser(const QString &username, const QString &password, QString *errorMessage)
{
    const QString trimmedUsername = username.trimmed();
    if (trimmedUsername.isEmpty() || password.isEmpty()) {
        if (errorMessage) *errorMessage = QObject::tr("账号和密码不能为空");
        return false;
    }

    QSqlQuery query(m_databaseManager.structDatabase());
    query.prepare(QStringLiteral("INSERT INTO user(username, password_hash, created_at) VALUES(:username, :password_hash, NOW(3))"));//NOW(3):MySQL 的日期时间函数，(3) 指定了秒的小数部分精度
    query.bindValue(QStringLiteral(":username"), trimmedUsername);
    query.bindValue(QStringLiteral(":password_hash"), PasswordUtil::hashPassword(password));

    if (!query.exec()) {
        if (errorMessage) {
            *errorMessage = query.lastError().text().contains(QStringLiteral("Duplicate"), Qt::CaseInsensitive)//Qt::CaseInsensitive:不区分大小写
                ? QObject::tr("账号已存在")
                : QObject::tr("注册失败：%1").arg(query.lastError().text());
        }
        return false;
    }

    return true;
}

bool UserRepository::validateUser(const QString &username, const QString &password) const
{
    QSqlQuery query(m_databaseManager.structDatabase());
    query.prepare(QStringLiteral("SELECT password_hash FROM user WHERE username=:username"));
    query.bindValue(QStringLiteral(":username"), username.trimmed());
    if (!query.exec() || !query.next()) {
        return false;
    }
    return query.value(0).toString() == PasswordUtil::hashPassword(password);
}

bool UserRepository::ensureDefaultRootUser()
{
    QSqlQuery query(m_databaseManager.structDatabase());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM user WHERE username='root'"));
    if (!query.exec() || !query.next()) {
        return false;
    }
    if (query.value(0).toInt() > 0) {
        return true;
    }
    QString error;
    return createUser(QStringLiteral("root"), QStringLiteral("root"), &error);
}
