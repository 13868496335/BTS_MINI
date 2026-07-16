#pragma once

#include <QString>

class DatabaseManager;

class UserRepository
{
public:
    explicit UserRepository(DatabaseManager &databaseManager);

    bool initialize();
    bool createUser(const QString &username, const QString &password, QString *errorMessage = nullptr);
    bool validateUser(const QString &username, const QString &password) const;

private:
    bool ensureDefaultRootUser();

    DatabaseManager &m_databaseManager;
};
