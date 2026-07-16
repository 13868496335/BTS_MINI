#include "monitor/MonitorWidget.h"

#include <QLabel>
#include <QVBoxLayout>

MonitorWidget::MonitorWidget(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    auto *label = new QLabel(QStringLiteral("数据采集监控模块预留页面"), this);
    label->setAlignment(Qt::AlignCenter);

    // 监控页后续可组合 chart、storage、采集服务等子模块。
    layout->addWidget(label);
}
