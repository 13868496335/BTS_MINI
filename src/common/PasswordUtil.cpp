#include "common/PasswordUtil.h"

#include <QCryptographicHash>

QString PasswordUtil::hashPassword(const QString &password)
{
    // 学习项目使用固定盐演示“不要明文存密码”的基本结构；生产项目应改为每用户随机盐和更强 KDF。
    const QByteArray salt("IndustrialTestTool.FixedSalt");
    const QByteArray digest = QCryptographicHash::hash(salt + password.toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(digest.toHex());
}
