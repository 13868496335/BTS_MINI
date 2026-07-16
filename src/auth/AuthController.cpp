#include "auth/AuthController.h"

#include "auth/UserRepository.h"

AuthController::AuthController(UserRepository &userRepository, QObject *parent)
    : QObject(parent)
    , m_userRepository(userRepository)
{
}

void AuthController::login(const QString &username, const QString &password)
{
    if (m_userRepository.validateUser(username, password)) {
        emit loginSucceeded(username.trimmed());
        return;
    }
    emit operationFailed(tr("账号或密码错误"));
}

void AuthController::registerUser(const QString &username, const QString &password)
{
    QString errorMessage;
    if (m_userRepository.createUser(username, password, &errorMessage)) {
        emit registerSucceeded(username.trimmed());
        return;
    }
    emit operationFailed(errorMessage);
}
