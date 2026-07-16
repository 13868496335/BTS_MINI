#pragma once

#include "domain/Models.h"

#include <QFrame>

class QLabel;
class QPaintEvent;

class ChannelCard : public QFrame
{
    Q_OBJECT

public:
    explicit ChannelCard(const ChannelInfo &info, QWidget *parent = nullptr);

    const ChannelInfo &info() const;
    ChannelSample latestSample() const;
    void setBarcode(const QString &barcode, const QString &tableName);
    void updateSample(const ChannelSample &sample);
    void setState(ChannelState state);
    void setSelected(bool selected);
    bool isSelected() const;
    void setColorPolicy(const ChannelColorPolicy &policy);
    bool hasSample() const;

signals:
    void clicked(const ChannelInfo &info, Qt::KeyboardModifiers modifiers);
    void doubleClicked(const ChannelInfo &info, const ChannelSample &sample);
    void contextRequested(const ChannelInfo &info, const QPoint &globalPos);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    void refreshStyle();
    void refreshContent();
    QString backgroundColor() const;

    ChannelInfo m_info;
    ChannelSample m_sample;
    ChannelColorPolicy m_policy;
    bool m_selected = false;
    bool m_hasSample = false;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_voltageLabel = nullptr;
    QLabel *m_currentLabel = nullptr;
    QLabel *m_runtimeLabel = nullptr;
    QLabel *m_indexLabel = nullptr;
};
