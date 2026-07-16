#include "ui/ChannelInfoDialog.h"

#include <QDialogButtonBox>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
QFrame *panel(QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setFrameShape(QFrame::StyledPanel);
    frame->setStyleSheet(QStringLiteral("QFrame{background:#ffffff;border:1px solid #dfe6ef;border-radius:5px;}"));
    return frame;
}

QString msToTime(qint64 ms)
{
    const qint64 s = ms / 1000;
    return QStringLiteral("%1:%2:%3.%4")
        .arg(s / 3600, 2, 10, QLatin1Char('0'))
        .arg((s / 60) % 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'))
        .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}
}

ChannelInfoDialog::ChannelInfoDialog(const ChannelInfo &info, const ChannelSample &sample, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("通道综合信息"));
    resize(1520, 760);
    setStyleSheet(QStringLiteral(
        "QDialog{background:#f8fafc;}"
        "QLabel{font-size:12px;color:#4b5563;}"
        "QTreeWidget,QTableWidget{background:#ffffff;border:1px solid #dfe6ef;gridline-color:#e5e7eb;font-size:12px;}"
        "QHeaderView::section{background:#f7f7f8;border:0;border-right:1px solid #e5e7eb;border-bottom:1px solid #e5e7eb;padding:7px;color:#4b5563;font-weight:600;}"
    ));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 14);
    root->setSpacing(10);

    auto *titleRow = new QHBoxLayout;
    auto *title = new QLabel(tr("通道综合信息"), this);
    title->setStyleSheet(QStringLiteral("font-size:18px;font-weight:700;color:#111827;"));
    auto *closeButton = new QPushButton(QStringLiteral("×"), this);
    closeButton->setFixedSize(24, 24);
    closeButton->setStyleSheet(QStringLiteral("QPushButton{border:0;border-radius:12px;background:#fb7185;color:white;font-weight:700;}"));
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    titleRow->addWidget(title);
    titleRow->addStretch();
    titleRow->addWidget(closeButton);
    root->addLayout(titleRow);

    auto *basicPanel = panel(this);
    auto *basicLayout = new QGridLayout(basicPanel);
    buildSummary(basicLayout, tr("基础信息"), {
        {tr("通道"), QStringLiteral("chn-%1-%2").arg(info.unitIndex).arg(info.channelIndex)},
        {tr("序列号"), QString::number((info.unitIndex - 1) * 1000 + info.channelIndex)},
        {tr("电压量程"), tr("5V")},
        {tr("测试ID"), QString::number(info.id > 0 ? info.id : 16457)},
        {tr("流程启动时间"), sample.pickupTime.isValid() ? sample.pickupTime.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")) : QStringLiteral("-")},
        {tr("辅助电压量程"), tr("5V")},
        {tr("测试名"), QStringLiteral("%1-%2-%3").arg(info.deviceId, QString::number(info.unitIndex), QString::number(info.channelIndex))},
        {tr("流程ID"), QStringLiteral("-")},
        {tr("电流量程"), tr("0mA")},
        {tr("条码"), info.barcode.isEmpty() ? QStringLiteral("-") : info.barcode},
        {tr("流程名"), tr("CYCLE_TEST_PAUSE.sch")},
        {tr("辅助温度量程"), tr("400℃")}
    });
    root->addWidget(basicPanel);

    auto *realtimePanel = panel(this);
    auto *realtimeLayout = new QGridLayout(realtimePanel);
    buildSummary(realtimeLayout, tr("实时数据"), {
        {tr("状态"), channelStateText(sample.state)},
        {tr("执行序号"), QString::number(sample.executeIndex)},
        {tr("步次能量"), QStringLiteral("%1Wh").arg(sample.energy, 0, 'f', 4)},
        {tr("采样时间"), sample.pickupTime.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"))},
        {tr("工步"), sample.workMode},
        {tr("电压"), QStringLiteral("%1V").arg(sample.voltage, 0, 'f', 4)},
        {tr("温度"), QStringLiteral("%1℃").arg(sample.temp, 0, 'f', 1)},
        {tr("步次测试时间"), msToTime(sample.stepRuntime)},
        {tr("工步号"), QString::number(sample.stepIndex)},
        {tr("电流"), QStringLiteral("%1A").arg(sample.current / 1000.0, 0, 'f', 4)},
        {tr("功率电压"), QStringLiteral("%1V").arg(sample.voltage, 0, 'f', 4)},
        {tr("流程测试时间"), msToTime(sample.runtime)},
        {tr("循环号"), QString::number(sample.loopIndex)},
        {tr("步次容量"), QStringLiteral("%1Ah").arg(sample.capacity, 0, 'f', 4)},
        {tr("备份电压"), QStringLiteral("0.0000V")},
        {tr("预约暂停"), QStringLiteral("-")}
    });
    root->addWidget(realtimePanel);

    auto *bottom = new QHBoxLayout;
    bottom->setSpacing(12);
    bottom->addWidget(buildProcedureTree(sample), 1);
    bottom->addWidget(buildProtectionTable(), 0);
    root->addLayout(bottom, 1);
}

void ChannelInfoDialog::buildSummary(QGridLayout *layout, const QString &title, const QList<QPair<QString, QString>> &items)
{
    auto *titleLabel = new QLabel(title, layout->parentWidget());
    titleLabel->setStyleSheet(QStringLiteral("font-weight:700;color:#111827;"));
    layout->addWidget(titleLabel, 0, 0, 1, 8);

    for (int i = 0; i < items.size(); ++i) {
        const int row = i % 3 + 1;
        const int group = i / 3;
        const int col = group * 2;
        auto *name = new QLabel(items.at(i).first + QStringLiteral("："), layout->parentWidget());
        auto *value = new QLabel(items.at(i).second, layout->parentWidget());
        value->setStyleSheet(QStringLiteral("color:#1683ff;"));
        layout->addWidget(name, row, col);
        layout->addWidget(value, row, col + 1);
    }
    layout->setHorizontalSpacing(14);
    layout->setVerticalSpacing(5);
    for (int col = 1; col < 8; col += 2) layout->setColumnStretch(col, 1);
}

QTreeWidget *ChannelInfoDialog::buildProcedureTree(const ChannelSample &sample)
{
    auto *tree = new QTreeWidget(this);
    tree->setColumnCount(11);
    tree->setHeaderLabels({tr("工步号"), tr("控制类型"), tr("模式"), tr("条件 1 / 条件表达式"), tr("条件 2"), tr("执行命令"), tr("动作"), tr("执行目标"), tr("采样间隔"), tr("电压间隔"), tr("电流间隔")});
    tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tree->header()->setStretchLastSection(false);
    tree->setRootIsDecorated(true);
    tree->setAlternatingRowColors(false);

    auto addStep = [&](int index, const QString &mode, const QString &condition, const QString &command) {
        auto *step = new QTreeWidgetItem(tree, {QString::number(index), tr("标准工步"), mode, condition, QString(), command, QString(), QString(), tr("1s"), tr("0mV"), tr("0mA")});
        if (mode.contains(QStringLiteral("充电"))) step->setForeground(2, QColor(QStringLiteral("#22c55e")));
        if (mode.contains(QStringLiteral("放电"))) step->setForeground(2, QColor(QStringLiteral("#f97316")));
        if (index == sample.stepIndex) {
            for (int c = 0; c < tree->columnCount(); ++c) step->setBackground(c, QColor(QStringLiteral("#dff3ff")));
        }
        new QTreeWidgetItem(step, {QString(), tr("条件"), QString(), tr("时间(秒) > 10"), QString(), tr("下一工步"), tr("转跳"), tr("下一工步"), tr("45s"), tr("0mV"), tr("0mA")});
        if (mode.contains(QStringLiteral("充电"))) {
            new QTreeWidgetItem(step, {QString(), tr("条件"), QString(), tr("电压(V) ≥ 4"), QString(), tr("下一工步"), tr("转跳"), tr("下一工步"), tr("45s"), tr("0mV"), tr("0mA")});
        }
        if (mode.contains(QStringLiteral("放电"))) {
            new QTreeWidgetItem(step, {QString(), tr("条件"), QString(), tr("电压(V) ≤ 3"), QString(), tr("下一工步"), tr("转跳"), tr("下一工步"), tr("45s"), tr("0mV"), tr("0mA")});
        }
        step->setExpanded(true);
    };

    addStep(1, tr("搁置"), QString(), tr("下一工步"));
    addStep(2, tr("恒流充电"), tr("29000mA"), tr("以恒定电流 29000mA 充电"));
    addStep(3, tr("恒流放电"), tr("29000mA"), tr("以恒定电流 29000mA 放电"));
    new QTreeWidgetItem(tree, {QStringLiteral("4"), tr("判断"), tr("循环"), QStringLiteral("2"), QString(), tr("循环小于 2 次，跳转到工步 3"), tr("转跳"), tr("工步 3"), tr("45s"), tr("0mV"), tr("0mA")});
    new QTreeWidgetItem(tree, {QStringLiteral("5"), tr("判断"), tr("循环"), QStringLiteral("5"), QString(), tr("循环小于 5 次，跳转到工步 2"), tr("转跳"), tr("工步 2"), tr("45s"), tr("0mV"), tr("0mA")});
    return tree;
}

QTableWidget *ChannelInfoDialog::buildProtectionTable()
{
    auto *table = new QTableWidget(this);
    table->setFixedWidth(260);
    table->setColumnCount(2);
    table->setHorizontalHeaderLabels({tr("保护项"), tr("保护值")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    const QList<QPair<QString, QString>> rows{
        {tr("保护模型"), QStringLiteral("2")},
        {tr("最大电压"), QStringLiteral("5 V")},
        {tr("最小电压"), QStringLiteral("-0.1 V")},
        {tr("最大备份电压"), QStringLiteral("5 V")},
        {tr("最小备份电压"), QStringLiteral("-0.1 V")},
        {tr("启用容量上限"), tr("禁用")},
        {tr("容量上限"), QStringLiteral("1.2 mAh")},
        {tr("电流上限"), QStringLiteral("30 A")},
        {tr("电流下限"), QStringLiteral("-30 A")},
        {tr("静置电压回检"), QStringLiteral("10 mV")},
        {tr("恒流电流超差百分比"), QStringLiteral("0.1 %")},
        {tr("恒流恒压电流超差百分比"), QStringLiteral("0.1 %")}
    };
    table->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        table->setItem(i, 0, new QTableWidgetItem(rows.at(i).first));
        table->setItem(i, 1, new QTableWidgetItem(rows.at(i).second));
    }
    return table;
}
