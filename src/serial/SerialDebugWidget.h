#pragma once

#include "config/SerialConfigManager.h"
#include "serial/SerialPacketQueue.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QPushButton;
class QSerialPort;
class QSpinBox;
class QTextEdit;
class QTimer;
class SerialStorageWorker;

class SerialDebugWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SerialDebugWidget(QWidget *parent = nullptr);
    ~SerialDebugWidget() override;

private slots:
    void refreshPorts();
    void toggleSerialPort();
    void sendData();
    void handleReadyRead();
    void handleVirtualTest();
    void saveCurrentConfig();
    void updateAutoSendTimer();

private:
    void setupUi();
    void loadConfigToUi();
    SerialPortConfig currentConfig() const;
    void appendLog(const QString &direction, const QByteArray &data);
    void enqueuePacket(const QString &direction, const QByteArray &data);
    QByteArray buildSendPayload(bool *ok) const;
    QString formatPayload(const QByteArray &data) const;
    bool hasValidSerialConfig() const;

    QComboBox *m_portCombo = nullptr;
    QComboBox *m_baudCombo = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QPushButton *m_openButton = nullptr;
    QPushButton *m_sendButton = nullptr;
    QPushButton *m_virtualTestButton = nullptr;
    QPushButton *m_clearLogButton = nullptr;
    QCheckBox *m_hexDisplayCheck = nullptr;
    QCheckBox *m_sendHexCheck = nullptr;
    QCheckBox *m_autoSendCheck = nullptr;
    QSpinBox *m_autoSendIntervalSpin = nullptr;
    QTextEdit *m_sendEdit = nullptr;
    QTextEdit *m_logEdit = nullptr;

    QSerialPort *m_serialPort = nullptr;
    QTimer *m_autoSendTimer = nullptr;
    SerialPacketQueue m_packetQueue;
    SerialStorageWorker *m_storageWorker = nullptr;
};
