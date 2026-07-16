#include "ui/LogDialog.h"

#include "storage/DatabaseManager.h"

#include <QHeaderView>
#include <QTableWidget>
#include <QVBoxLayout>

LogDialog::LogDialog(DatabaseManager &database, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("设备日志"));
    resize(920, 520);
    auto *layout = new QVBoxLayout(this);
    m_table = new QTableWidget(this);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({tr("时间"), tr("设备"), tr("级别"), tr("消息")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(m_table);

    const auto rows = database.loadDeviceLogs();
    m_table->setRowCount(rows.size());
    for (int r = 0; r < rows.size(); ++r) {
        for (int c = 0; c < rows.at(r).size(); ++c) {
            m_table->setItem(r, c, new QTableWidgetItem(rows.at(r).at(c)));
        }
    }
}
