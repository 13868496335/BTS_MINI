#pragma once

#include "domain/Models.h"

#include <QHash>
#include <QMainWindow>
#include <QPoint>
#include <QSet>

class AcquisitionService;
class ChannelCard;
class DatabaseManager;
class DeviceClient;
class QLabel;
class QPushButton;
class QRubberBand;
class QSpinBox;
class QStackedWidget;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;
class VirtualDeviceServer;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(DatabaseManager &database, QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    enum TreeType { ServerNode = 1, DeviceNode = 2, UnitNode = 3 };

    void setupUi();
    QWidget *createHomePage();
    QWidget *createDebugPage();
    QWidget *createPlaceholderPage(const QString &title);
    void loadDeviceTree();
    void loadChannelPanel(const DeviceInfo &device);
    void clearChannelPanel();
    void appendLog(const QString &message);
    void updateCommsStatus(bool online);
    void showChannelContextMenu(const ChannelInfo &info, const QPoint &globalPos);
    void selectOnly(ChannelCard *card);
    void toggleCard(ChannelCard *card, Qt::KeyboardModifiers modifiers);
    void clearSelection();
    void applyRubberBandSelection();
    void beginRubberBand(const QPoint &panelPos);
    void updateRubberBand(const QPoint &panelPos);
    void finishRubberBand(const QPoint &panelPos, ChannelCard *releasedCard, Qt::KeyboardModifiers modifiers);
    QList<ChannelInfo> selectedChannelInfos() const;
    void startSelectedChannels();
    void updateCurrentDeviceTreeState(bool online);
    void flushPendingSamples();
    ChannelCard *card(const QString &deviceId, int unitIndex, int channelIndex) const;
    DeviceInfo currentDevice() const;
    DeviceInfo deviceFromItem(QTreeWidgetItem *item) const;
    qint64 serverIdFromItem(QTreeWidgetItem *item) const;
    bool createServerDialog(qint64 *serverId);
    bool createDeviceDialog(qint64 preferredServerId = 0);
    void openColorConfig();

private slots:
    void connectSelectedDevice();
    void handleSample(const ChannelSample &sample);
    void startChannel(const ChannelInfo &info);
    void pauseChannel(const ChannelInfo &info);
    void resumeChannel(const ChannelInfo &info);
    void stopChannel(const ChannelInfo &info);
    void editBarcode(const ChannelInfo &info);
    void openChannelData(const ChannelInfo &info);
    void openChannelInfo(const ChannelInfo &info, const ChannelSample &sample);

private:
    DatabaseManager &m_database;
    QStackedWidget *m_rootStack = nullptr;
    QWidget *m_treeToolbar = nullptr;
    QTreeWidget *m_deviceTree = nullptr;
    QWidget *m_channelPanel = nullptr;
    QVBoxLayout *m_channelLayout = nullptr;
    QLabel *m_emptyHomeLabel = nullptr;
    QLabel *m_logLabel = nullptr;
    QLabel *m_insertTpsLabel = nullptr;
    QLabel *m_queryTpsLabel = nullptr;
    QLabel *m_commLabel = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QSpinBox *m_frequencySpin = nullptr;
    QPushButton *m_serverButton = nullptr;
    QPushButton *m_samplingButton = nullptr;
    QPushButton *m_startButton = nullptr;
    QRubberBand *m_rubberBand = nullptr;

    VirtualDeviceServer *m_server = nullptr;
    DeviceClient *m_client = nullptr;
    AcquisitionService *m_acquisition = nullptr;
    QTimer *m_tpsTimer = nullptr;
    QTimer *m_uiFlushTimer = nullptr;
    DeviceInfo m_currentDevice;
    ChannelColorPolicy m_colorPolicy;
    QPoint m_dragStart;
    bool m_draggingSelection = false;
    QHash<QString, ChannelCard *> m_cards;
    QHash<QString, ChannelSample> m_pendingSamples;
    QSet<ChannelCard *> m_selectedCards;
};
