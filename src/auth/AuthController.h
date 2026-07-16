#pragma once

#include <QObject>

class UserRepository;

class AuthController : public QObject
{
    Q_OBJECT

public:
    explicit AuthController(UserRepository &userRepository, QObject *parent = nullptr);

    Q_INVOKABLE void login(const QString &username, const QString &password);
    Q_INVOKABLE void registerUser(const QString &username, const QString &password);

signals:
    void loginSucceeded(const QString &username);
    void registerSucceeded(const QString &username);
    void operationFailed(const QString &message);

private:
    UserRepository &m_userRepository;
};
