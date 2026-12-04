import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Journal des alertes : déduites par l'écran des changements d'état, la plus
// récente en haut ; les alertes non acquittées sont mises en évidence
Item {
    id: view
    property var alerts: []
    property bool onlyImportant: false
    signal acknowledgeRequested()

    readonly property var shown: onlyImportant ? alerts.filter(a => a.level !== "info") : alerts
    readonly property int pending: alerts.filter(a => !a.acknowledged).length
    readonly property int pendingCritical: alerts.filter(a => !a.acknowledged && a.level === "critical").length

    function levelColor(level) {
        return level === "critical" ? window.badColor : level === "warning" ? window.warnColor : window.infoColor
    }
    function levelText(level) {
        return level === "critical" ? qsTr("critique") : level === "warning" ? qsTr("avertissement") : qsTr("information")
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // Synthèse, filtre et acquittement
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            Label {
                text: view.pending === 0 ? qsTr("Aucune alerte à acquitter")
                    : qsTr("%1 alerte(s) à acquitter, dont %2 critique(s)").arg(view.pending).arg(view.pendingCritical)
                color: view.pendingCritical > 0 ? window.badColor : view.pending > 0 ? window.warnColor : window.okColor
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            CheckBox {
                text: qsTr("Critiques et avertissements seulement")
                checked: view.onlyImportant
                onToggled: view.onlyImportant = checked
            }
            Button {
                text: qsTr("Tout acquitter")
                enabled: view.pending > 0
                onClicked: view.acknowledgeRequested()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: view.shown
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                required property var modelData
                width: list.width
                height: 52
                radius: 4
                color: modelData.acknowledged ? palette.base : "#2a2230"
                border.color: modelData.acknowledged ? palette.mid : view.levelColor(modelData.level)
                border.width: modelData.acknowledged ? 1 : 2

                // Bande de couleur du niveau
                Rectangle {
                    width: 6
                    height: parent.height
                    radius: 3
                    color: view.levelColor(modelData.level)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 18
                    anchors.rightMargin: 12
                    spacing: 16

                    Label {
                        text: modelData.time
                        font.family: "monospace"
                        color: window.mutedColor
                    }
                    Label {
                        Layout.preferredWidth: 110
                        text: view.levelText(modelData.level)
                        color: view.levelColor(modelData.level)
                        font.bold: true
                    }
                    Column {
                        Layout.fillWidth: true
                        Label {
                            width: parent.width
                            text: modelData.text
                            font.bold: !modelData.acknowledged
                            elide: Text.ElideRight
                        }
                        Label {
                            width: parent.width
                            text: qsTr("constaté par ") + modelData.observers.join(", ")
                            color: window.mutedColor
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                    Label {
                        visible: modelData.acknowledged
                        text: qsTr("acquittée")
                        color: window.mutedColor
                        font.pixelSize: 11
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                text: qsTr("Aucune alerte depuis le lancement de l'écran")
                color: window.mutedColor
            }
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Alertes déduites par l'écran depuis son lancement. Historique complet d'un nœud : journalctl -u meshd sur ce nœud.")
            color: window.mutedColor
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }
    }
}
