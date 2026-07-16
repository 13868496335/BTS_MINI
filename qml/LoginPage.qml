import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 980
    height: 620
    visible: true
    title: qsTr("BTS 工业电芯测试上位机")
    color: "#0f172a"

    property bool registerMode: false

    Connections {
        target: authController
        function onOperationFailed(message) {
            messageLabel.text = message
            messageLabel.color = "#ef4444"
        }
        function onRegisterSucceeded(username) {
            messageLabel.text = qsTr("注册成功，请返回登录")
            messageLabel.color = "#22c55e"
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#0f172a" }
            GradientStop { position: 1.0; color: "#1e293b" }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 56
        spacing: 46

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            Item { Layout.fillHeight: true }

            Label {
                text: qsTr("Battery Test System")
                color: "#e2e8f0"
                font.pixelSize: 42
                font.bold: true
            }
            Label {
                text: qsTr("工业电芯测试 · 数据采集 · 流程监控")
                color: "#93c5fd"
                font.pixelSize: 22
            }
            Label {
                Layout.maximumWidth: 520
                text: qsTr("面向设备、单元、通道的工业上位机架构，支持虚拟中位机调试、实时采集、MySQL 数据落库和通道级测试管理。")
                color: "#cbd5e1"
                wrapMode: Text.WordWrap
                font.pixelSize: 15
                lineHeight: 1.25
            }

            RowLayout {
                spacing: 10
                Repeater {
                    model: [qsTr("QMYSQL"), qsTr("TCP JSON"), qsTr("80 Channels"), qsTr("Thread Pool")]
                    Rectangle {
                        radius: 4
                        color: "#172554"
                        border.color: "#2563eb"
                        implicitWidth: tagText.implicitWidth + 22
                        implicitHeight: 30
                        Label {
                            id: tagText
                            anchors.centerIn: parent
                            text: modelData
                            color: "#bfdbfe"
                            font.pixelSize: 13
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }
        }

        Rectangle {
            Layout.preferredWidth: 360
            Layout.alignment: Qt.AlignVCenter
            radius: 8
            color: "#ffffff"
            border.color: "#dbe4f0"
            implicitHeight: formColumn.implicitHeight + 56

            ColumnLayout {
                id: formColumn
                anchors.fill: parent
                anchors.margins: 28
                spacing: 14

                Label {
                    text: root.registerMode ? qsTr("注册账号") : qsTr("系统登录")
                    color: "#0f172a"
                    font.pixelSize: 26
                    font.bold: true
                    Layout.alignment: Qt.AlignHCenter
                }

                Label {
                    text: root.registerMode ? qsTr("账号将写入 bts-struct.user") : qsTr("默认账号 root / root")
                    color: "#64748b"
                    font.pixelSize: 13
                    Layout.alignment: Qt.AlignHCenter
                }

                TextField {
                    id: usernameField
                    Layout.fillWidth: true
                    placeholderText: qsTr("账号")
                    selectByMouse: true
                    text: root.registerMode ? "" : "root"
                }

                TextField {
                    id: passwordField
                    Layout.fillWidth: true
                    placeholderText: qsTr("密码")
                    echoMode: TextInput.Password
                    selectByMouse: true
                    text: root.registerMode ? "" : "root"
                    onAccepted: actionButton.clicked()
                }

                Label {
                    id: messageLabel
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: ""
                    font.pixelSize: 13
                }

                Button {
                    id: actionButton
                    Layout.fillWidth: true
                    text: root.registerMode ? qsTr("注册") : qsTr("登录")
                    onClicked: {
                        messageLabel.text = ""
                        if (root.registerMode) {
                            authController.registerUser(usernameField.text, passwordField.text)
                        } else {
                            authController.login(usernameField.text, passwordField.text)
                        }
                    }
                }

                Button {
                    Layout.fillWidth: true
                    flat: true
                    text: root.registerMode ? qsTr("已有账号，返回登录") : qsTr("没有账号，注册一个")
                    onClicked: {
                        root.registerMode = !root.registerMode
                        messageLabel.text = ""
                        usernameField.text = root.registerMode ? "" : "root"
                        passwordField.text = root.registerMode ? "" : "root"
                    }
                }
            }
        }
    }
}
