#pragma once

#include "domain/Models.h"

#include <QMainWindow>

class DatabaseManager;
class QLabel;
class QTreeWidget;

class ChannelDataWindow : public QMainWindow
{
    Q_OBJECT

public:
    ChannelDataWindow(DatabaseManager &database, const ChannelInfo &info, QWidget *parent = nullptr);

private:
    QTreeWidget *buildTreeTable(const QList<ChannelSample> &samples);
    QLabel *m_tooltipLabel = nullptr;
};
