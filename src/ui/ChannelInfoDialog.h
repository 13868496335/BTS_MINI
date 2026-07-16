#pragma once

#include "domain/Models.h"

#include <QDialog>

class QGridLayout;
class QTableWidget;
class QTreeWidget;

class ChannelInfoDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ChannelInfoDialog(const ChannelInfo &info, const ChannelSample &sample, QWidget *parent = nullptr);

private:
    void buildSummary(QGridLayout *layout, const QString &title, const QList<QPair<QString, QString>> &items);
    QTreeWidget *buildProcedureTree(const ChannelSample &sample);
    QTableWidget *buildProtectionTable();
};
