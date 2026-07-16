#include "ui/ChannelCard.h"

#include <QContextMenuEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

ChannelCard::ChannelCard(const ChannelInfo &info, QWidget *parent)
    : QFrame(parent)
    , m_info(info)
{
    setObjectName(QStringLiteral("channelCard"));
    setMinimumSize(96, 104);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(7, 5, 7, 4);
    layout->setSpacing(2);

    m_stateLabel = new QLabel(tr("无料"), this);
    m_voltageLabel = new QLabel(this);
    m_currentLabel = new QLabel(this);
    m_runtimeLabel = new QLabel(this);
    m_indexLabel = new QLabel(QStringLiteral("%1-%2").arg(m_info.unitIndex).arg(m_info.channelIndex), this);
    m_indexLabel->setAlignment(Qt::AlignCenter);

    layout->addWidget(m_stateLabel);
    layout->addStretch();
    layout->addWidget(m_voltageLabel);
    layout->addWidget(m_currentLabel);
    layout->addWidget(m_runtimeLabel);
    layout->addStretch();
    layout->addWidget(m_indexLabel);

    refreshContent();
    refreshStyle();
}

const ChannelInfo &ChannelCard::info() const
{
    return m_info;
}

ChannelSample ChannelCard::latestSample() const
{
    return m_sample;
}

void ChannelCard::setBarcode(const QString &barcode, const QString &tableName)
{
    m_info.barcode = barcode;
    m_info.tableName = tableName;
}

void ChannelCard::updateSample(const ChannelSample &sample)
{
    m_sample = sample;
    m_hasSample = true;
    m_info.state = sample.state;
    refreshContent();
    refreshStyle();
}

void ChannelCard::setState(ChannelState state)
{
    m_info.state = state;
    m_sample.state = state;
    refreshContent();
    refreshStyle();
}

void ChannelCard::setSelected(bool selected)
{
    if (m_selected == selected) return;
    m_selected = selected;
    refreshStyle();
}

bool ChannelCard::isSelected() const
{
    return m_selected;
}

void ChannelCard::setColorPolicy(const ChannelColorPolicy &policy)
{
    m_policy = policy;
    refreshStyle();
}

bool ChannelCard::hasSample() const
{
    return m_hasSample;
}

void ChannelCard::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent(event);
    if (!m_selected) return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRect circle(width() - 22, height() - 22, 16, 16);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(m_policy.selectedBorder));
    painter.drawEllipse(circle);

    painter.setPen(QPen(Qt::white, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const QPoint p1(circle.left() + 4, circle.center().y());
    const QPoint p2(circle.left() + 7, circle.bottom() - 4);
    const QPoint p3(circle.right() - 3, circle.top() + 4);
    painter.drawLine(p1, p2);
    painter.drawLine(p2, p3);
}

void ChannelCard::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit clicked(m_info, event->modifiers());
        event->accept();
        return;
    }
    QFrame::mousePressEvent(event);
}

void ChannelCard::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit doubleClicked(m_info, m_sample);
        event->accept();
        return;
    }
    QFrame::mouseDoubleClickEvent(event);
}

void ChannelCard::contextMenuEvent(QContextMenuEvent *event)
{
    emit contextRequested(m_info, event->globalPos());
}

void ChannelCard::refreshStyle()
{
    const QString border = m_selected
        ? QStringLiteral("3px solid %1").arg(m_policy.selectedBorder)
        : QStringLiteral("1px solid #e5e7eb");
    setStyleSheet(QStringLiteral(
        "QFrame#channelCard{background:%1;border:%2;border-radius:0px;}"
        "QLabel{color:#111827;font-family:Consolas,'Microsoft YaHei';font-size:12px;}").arg(backgroundColor(), border));
    m_voltageLabel->setStyleSheet(QStringLiteral("font-family:Consolas;font-size:14px;font-weight:600;color:#111827;"));
    layout()->setContentsMargins(7, 5, 7, 4);
    update();
}

void ChannelCard::refreshContent()
{
    if (!m_hasSample) {
        m_stateLabel->setText(tr("无料"));
        m_voltageLabel->clear();
        m_currentLabel->clear();
        m_runtimeLabel->clear();
        m_voltageLabel->setVisible(false);
        m_currentLabel->setVisible(false);
        m_runtimeLabel->setVisible(false);
        return;
    }

    m_voltageLabel->setVisible(true);
    m_currentLabel->setVisible(true);
    m_runtimeLabel->setVisible(true);
    m_stateLabel->setText(channelStateText(m_sample.state));
    m_voltageLabel->setText(QStringLiteral("%1 V").arg(m_sample.voltage, 0, 'f', 4));
    m_currentLabel->setText(QStringLiteral("%1 mA").arg(m_sample.current, 0, 'f', 4));
    const qint64 totalSeconds = m_sample.runtime / 1000;
    m_runtimeLabel->setText(QStringLiteral("%1:%2:%3")
        .arg(totalSeconds / 3600, 2, 10, QLatin1Char('0'))
        .arg((totalSeconds / 60) % 60, 2, 10, QLatin1Char('0'))
        .arg(totalSeconds % 60, 2, 10, QLatin1Char('0')));
}

QString ChannelCard::backgroundColor() const
{
    if (!m_hasSample) return QStringLiteral("#c58282");
    if (m_info.state == ChannelState::Paused) return m_policy.paused;
    if (m_info.state == ChannelState::Stopped) return m_policy.stopped;
    if (m_info.state == ChannelState::Offline) return m_policy.offline;
    const QString mode = m_sample.workMode.toUpper();
    if (mode.contains(QStringLiteral("CC")) || m_sample.workMode.contains(QStringLiteral("充电"))) return m_policy.cc;
    if (mode.contains(QStringLiteral("DC")) || m_sample.workMode.contains(QStringLiteral("放电"))) return m_policy.dc;
    if (m_info.state == ChannelState::Waiting) return m_policy.waiting;
    return m_policy.rest;
}
