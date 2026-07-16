#pragma once

#include <QDialog>

class DatabaseManager;
class QTableWidget;

class LogDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LogDialog(DatabaseManager &database, QWidget *parent = nullptr);

private:
    QTableWidget *m_table = nullptr;
};
