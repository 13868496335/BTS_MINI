#include "ui/ChannelDataWindow.h"

#include "storage/DatabaseManager.h"

#include <QChart>
#include <QChartView>
#include <QCursor>
#include <QDateTimeAxis>
#include <QHeaderView>
#include <QLabel>
#include <QLineSeries>
#include <QMap>
#include <QMouseEvent>
#include <QPainter>
#include <QSplitter>
#include <QTreeWidget>
#include <QValueAxis>
#include <QWheelEvent>
#include <QtMath>

#include <limits>

namespace {
class ZoomableChartView : public QChartView
{
public:
    explicit ZoomableChartView(QChart *chart, QWidget *parent = nullptr)
        : QChartView(chart, parent)
    {
        setRubberBand(QChartView::RectangleRubberBand);
    }

protected:
    void wheelEvent(QWheelEvent *event) override
    {
        const qreal factor = event->angleDelta().y() > 0 ? 0.85 : 1.15;
        chart()->zoom(factor);
        event->accept();
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::RightButton) {
            chart()->zoomReset();
            event->accept();
            return;
        }
        QChartView::mousePressEvent(event);
    }
};

void expandRange(double value, double *minValue, double *maxValue)
{
    if (!qIsFinite(value)) return;
    *minValue = qMin(*minValue, value);
    *maxValue = qMax(*maxValue, value);
}

void normalizeRange(double *minValue, double *maxValue, double fallbackCenter)
{
    if (!qIsFinite(*minValue) || !qIsFinite(*maxValue)) {
        *minValue = fallbackCenter - 1.0;
        *maxValue = fallbackCenter + 1.0;
        return;
    }
    if (qFuzzyCompare(*minValue, *maxValue)) {
        const double center = *minValue;
        const double padding = qMax(qAbs(center) * 0.02, 0.01);
        *minValue = center - padding;
        *maxValue = center + padding;
        return;
    }
    const double padding = (*maxValue - *minValue) * 0.08;
    *minValue -= padding;
    *maxValue += padding;
}

QString msText(qint64 ms)
{
    const qint64 totalSeconds = ms / 1000;
    return QStringLiteral("%1:%2:%3.%4")
        .arg(totalSeconds / 3600, 2, 10, QLatin1Char('0'))
        .arg((totalSeconds / 60) % 60, 2, 10, QLatin1Char('0'))
        .arg(totalSeconds % 60, 2, 10, QLatin1Char('0'))
        .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}
}

ChannelDataWindow::ChannelDataWindow(DatabaseManager &database, const ChannelInfo &info, QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("通道数据 - %1-%2").arg(info.unitIndex).arg(info.channelIndex));
    resize(1540, 820);
    setStyleSheet(QStringLiteral(
        "QTreeWidget{font-size:12px;border:0;}"
        "QHeaderView::section{background:#f8fafc;padding:5px;border:0;border-bottom:1px solid #e5e7eb;}"));

    const QList<ChannelSample> samples = database.loadChannelSamples(info.deviceId, info.unitIndex, info.channelIndex, 3000);

    auto *splitter = new QSplitter(this);
    splitter->setOrientation(Qt::Horizontal);
    auto *chart = new QChart;
    chart->setTitle(samples.isEmpty() ? tr("暂无曲线数据") : tr("记录时间-电压-电流-容量-能量"));
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignTop);

    auto *capacitySeries = new QLineSeries(chart);
    auto *voltageSeries = new QLineSeries(chart);
    auto *currentSeries = new QLineSeries(chart);
    auto *energySeries = new QLineSeries(chart);
    capacitySeries->setName(tr("容量(mAh)"));
    voltageSeries->setName(tr("电压(V)"));
    currentSeries->setName(tr("电流(mA)"));
    energySeries->setName(tr("能量(mWh)"));

    double minCapacity = std::numeric_limits<double>::max();
    double maxCapacity = std::numeric_limits<double>::lowest();
    double minVoltage = std::numeric_limits<double>::max();
    double maxVoltage = std::numeric_limits<double>::lowest();
    double minCurrent = std::numeric_limits<double>::max();
    double maxCurrent = std::numeric_limits<double>::lowest();
    double minEnergy = std::numeric_limits<double>::max();
    double maxEnergy = std::numeric_limits<double>::lowest();
    QDateTime minTime;
    QDateTime maxTime;
    const QDateTime fallbackStart = QDateTime::currentDateTime().addSecs(-qMax(1, samples.size()));

    for (int i = 0; i < samples.size(); ++i) {
        const ChannelSample &s = samples.at(i);
        const QDateTime time = s.pickupTime.isValid() ? s.pickupTime : fallbackStart.addSecs(i);
        const qint64 x = time.toMSecsSinceEpoch();
        capacitySeries->append(x, s.capacity);
        voltageSeries->append(x, s.voltage);
        currentSeries->append(x, s.current);
        energySeries->append(x, s.energy);
        expandRange(s.capacity, &minCapacity, &maxCapacity);
        expandRange(s.voltage, &minVoltage, &maxVoltage);
        expandRange(s.current, &minCurrent, &maxCurrent);
        expandRange(s.energy, &minEnergy, &maxEnergy);
        if (!minTime.isValid() || time < minTime) minTime = time;
        if (!maxTime.isValid() || time > maxTime) maxTime = time;
    }

    chart->addSeries(capacitySeries);
    chart->addSeries(voltageSeries);
    chart->addSeries(currentSeries);
    chart->addSeries(energySeries);

    auto *axisX = new QDateTimeAxis(chart);
    axisX->setFormat(QStringLiteral("hh:mm:ss"));
    axisX->setTitleText(tr("时间"));
    if (minTime.isValid() && maxTime.isValid()) {
        if (minTime == maxTime) {
            minTime = minTime.addSecs(-30);
            maxTime = maxTime.addSecs(30);
        }
        axisX->setRange(minTime, maxTime);
    } else {
        axisX->setRange(QDateTime::currentDateTime().addSecs(-30), QDateTime::currentDateTime().addSecs(30));
    }
    chart->addAxis(axisX, Qt::AlignBottom);

    normalizeRange(&minCapacity, &maxCapacity, 0.0);
    normalizeRange(&minVoltage, &maxVoltage, 3.7);
    normalizeRange(&minCurrent, &maxCurrent, 0.0);
    normalizeRange(&minEnergy, &maxEnergy, 0.0);

    auto *axisCapacity = new QValueAxis(chart);
    axisCapacity->setTitleText(tr("Y1 容量(mAh)"));
    axisCapacity->setLabelsColor(QColor(QStringLiteral("#f59e0b")));
    axisCapacity->setLinePenColor(QColor(QStringLiteral("#f59e0b")));
    axisCapacity->setRange(minCapacity, maxCapacity);
    chart->addAxis(axisCapacity, Qt::AlignLeft);

    auto *axisVoltage = new QValueAxis(chart);
    axisVoltage->setTitleText(tr("Y2 电压(V)"));
    axisVoltage->setLabelsColor(QColor(QStringLiteral("#65a30d")));
    axisVoltage->setLinePenColor(QColor(QStringLiteral("#65a30d")));
    axisVoltage->setRange(minVoltage, maxVoltage);
    chart->addAxis(axisVoltage, Qt::AlignLeft);

    auto *axisCurrent = new QValueAxis(chart);
    axisCurrent->setTitleText(tr("Y3 电流(mA)"));
    axisCurrent->setLabelsColor(QColor(QStringLiteral("#2563eb")));
    axisCurrent->setLinePenColor(QColor(QStringLiteral("#2563eb")));
    axisCurrent->setRange(minCurrent, maxCurrent);
    chart->addAxis(axisCurrent, Qt::AlignRight);

    auto *axisEnergy = new QValueAxis(chart);
    axisEnergy->setTitleText(tr("Y4 能量(mWh)"));
    axisEnergy->setLabelsColor(QColor(QStringLiteral("#ef4444")));
    axisEnergy->setLinePenColor(QColor(QStringLiteral("#ef4444")));
    axisEnergy->setRange(minEnergy, maxEnergy);
    chart->addAxis(axisEnergy, Qt::AlignRight);

    capacitySeries->attachAxis(axisX);
    capacitySeries->attachAxis(axisCapacity);
    voltageSeries->attachAxis(axisX);
    voltageSeries->attachAxis(axisVoltage);
    currentSeries->attachAxis(axisX);
    currentSeries->attachAxis(axisCurrent);
    energySeries->attachAxis(axisX);
    energySeries->attachAxis(axisEnergy);

    auto *chartView = new ZoomableChartView(chart, splitter);
    chartView->setRenderHint(QPainter::Antialiasing);

    m_tooltipLabel = new QLabel(chartView);
    m_tooltipLabel->setStyleSheet(QStringLiteral("background:#111827;color:white;border-radius:4px;padding:5px;"));
    m_tooltipLabel->hide();

    auto connectHover = [this](QLineSeries *series) {
        connect(series, &QLineSeries::hovered, this, [this, series](const QPointF &point, bool state) {
            if (!state) {
                m_tooltipLabel->hide();
                return;
            }
            const QDateTime time = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(point.x()));
            m_tooltipLabel->setText(QStringLiteral("%1\n%2: %3")
                .arg(time.toString(QStringLiteral("hh:mm:ss.zzz")), series->name(), QString::number(point.y(), 'f', 4)));
            m_tooltipLabel->adjustSize();
            m_tooltipLabel->move(m_tooltipLabel->parentWidget()->mapFromGlobal(QCursor::pos()) + QPoint(12, 12));
            m_tooltipLabel->show();
        });
    };
    connectHover(capacitySeries);
    connectHover(voltageSeries);
    connectHover(currentSeries);
    connectHover(energySeries);

    splitter->addWidget(chartView);
    splitter->addWidget(buildTreeTable(samples));
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({770, 770});
    setCentralWidget(splitter);
}

QTreeWidget *ChannelDataWindow::buildTreeTable(const QList<ChannelSample> &samples)
{
    auto *tree = new QTreeWidget(this);
    tree->setColumnCount(12);
    tree->setHeaderLabels({tr("序号"), tr("电压(V)"), tr("电流(mA)"), tr("容量(mAh)"), tr("能量(mWh)"),
                           tr("功率/电阻"), tr("步次时间"), tr("流程时间"), tr("采样时间"),
                           tr("备份电压(V)"), tr("功率电压(V)"), tr("数据来源")});
    tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tree->setRootIsDecorated(true);

    QMap<int, QMap<int, QList<ChannelSample>>> grouped;
    for (const ChannelSample &s : samples) grouped[s.loopIndex][s.stepIndex].append(s);

    for (auto loopIt = grouped.cbegin(); loopIt != grouped.cend(); ++loopIt) {
        double chargeCapacity = 0.0;
        double dischargeCapacity = 0.0;
        double chargeEnergy = 0.0;
        double dischargeEnergy = 0.0;
        for (auto stepIt = loopIt.value().cbegin(); stepIt != loopIt.value().cend(); ++stepIt) {
            for (const ChannelSample &s : stepIt.value()) {
                if (s.current >= 0) {
                    chargeCapacity = qMax(chargeCapacity, s.capacity);
                    chargeEnergy = qMax(chargeEnergy, s.energy);
                } else {
                    dischargeCapacity = qMax(dischargeCapacity, s.capacity);
                    dischargeEnergy = qMax(dischargeEnergy, s.energy);
                }
            }
        }
        auto *loopItem = new QTreeWidgetItem(tree, {
            tr("循环 %1").arg(loopIt.key()),
            QString(),
            tr("充电容量: %1 mAh").arg(chargeCapacity, 0, 'f', 4),
            tr("放电容量: %1 mAh").arg(dischargeCapacity, 0, 'f', 4),
            tr("充电能量: %1 mWh").arg(chargeEnergy, 0, 'f', 4),
            tr("放电能量: %1 mWh").arg(dischargeEnergy, 0, 'f', 4)
        });
        loopItem->setExpanded(true);

        for (auto stepIt = loopIt.value().cbegin(); stepIt != loopIt.value().cend(); ++stepIt) {
            const QList<ChannelSample> stepSamples = stepIt.value();
            const ChannelSample first = stepSamples.isEmpty() ? ChannelSample() : stepSamples.first();
            const ChannelSample last = stepSamples.isEmpty() ? ChannelSample() : stepSamples.last();
            auto *stepItem = new QTreeWidgetItem(loopItem, {
                tr("工步 %1 - %2").arg(stepIt.key()).arg(last.workMode),
                QString::number(last.voltage, 'f', 4),
                QString::number(last.current, 'f', 4),
                QString::number(last.capacity, 'f', 4),
                QString::number(last.energy, 'f', 4),
                QStringLiteral("-"),
                msText(last.stepRuntime),
                msText(last.runtime),
                first.pickupTime.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz")),
                QString::number(last.voltage, 'f', 4),
                QString::number(last.voltage, 'f', 4),
                tr("在线")
            });

            for (int i = 0; i < stepSamples.size(); ++i) {
                const ChannelSample &s = stepSamples.at(i);
                new QTreeWidgetItem(stepItem, {
                    QString::number(i + 1),
                    QString::number(s.voltage, 'f', 4),
                    QString::number(s.current, 'f', 4),
                    QString::number(s.capacity, 'f', 4),
                    QString::number(s.energy, 'f', 4),
                    QStringLiteral("-"),
                    msText(s.stepRuntime),
                    msText(s.runtime),
                    s.pickupTime.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz")),
                    QString::number(s.voltage, 'f', 4),
                    QString::number(s.voltage, 'f', 4),
                    tr("在线")
                });
            }
        }
    }
    return tree;
}
