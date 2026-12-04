import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Tableau des nœuds : ce qu'en voit l'écran, et ce qu'en disent les autres nœuds
Item {
    id: view
    property var nodes: []
    property int selectedId: -1
    signal nodeSelected(int id)

    // Largeur de chaque colonne, en part de la largeur totale
    readonly property var columns: [0.12, 0.2, 0.3, 0.14, 0.1, 0.14]
    readonly property var titles: [qsTr("Nœud"), qsTr("Écran"), qsTr("Maillage (vu par les autres nœuds)"),
                                   qsTr("En marche depuis"), qsTr("Manqués"), qsTr("Données")]

    function duration(s) {
        if (s < 0) return "—"
        if (s < 60) return qsTr("%1 s").arg(s)
        if (s < 3600) return qsTr("%1 min").arg(Math.floor(s / 60))
        return qsTr("%1 h %2 min").arg(Math.floor(s / 3600)).arg(Math.floor(s % 3600 / 60))
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // En-tête
        Row {
            Layout.fillWidth: true
            Repeater {
                model: view.titles
                Label {
                    width: view.width * view.columns[index]
                    padding: 8
                    text: modelData
                    color: window.mutedColor
                    font.bold: true
                }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: view.nodes
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                required property var modelData
                required property int index
                width: list.width
                height: 56
                color: modelData.id === view.selectedId ? "#24324a" : index % 2 ? palette.alternateBase : palette.base

                MouseArea {
                    anchors.fill: parent
                    onClicked: view.nodeSelected(modelData.id)
                }

                Row {
                    anchors.fill: parent

                    // Nœud
                    Label {
                        width: view.width * view.columns[0]
                        height: parent.height
                        leftPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        text: modelData.name
                        font.pixelSize: 16
                        font.bold: true
                    }

                    // Écran : joignable ou non, et pourquoi
                    Column {
                        width: view.width * view.columns[1]
                        anchors.verticalCenter: parent.verticalCenter
                        leftPadding: 8
                        Label {
                            text: modelData.reachable ? qsTr("● joignable") : qsTr("● injoignable")
                            color: modelData.reachable ? window.okColor : window.badColor
                        }
                        Label {
                            visible: !modelData.reachable && modelData.screenError !== ""
                            width: parent.width - 16
                            text: modelData.screenError
                            color: window.mutedColor
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }

                    // Maillage : en ligne ou perdu, et selon qui
                    Column {
                        width: view.width * view.columns[2]
                        anchors.verticalCenter: parent.verticalCenter
                        leftPadding: 8
                        Label {
                            text: modelData.mesh === "up" ? qsTr("● en ligne")
                                : modelData.mesh === "lost" ? qsTr("● perdu") : qsTr("● inconnu")
                            color: modelData.mesh === "up" ? window.okColor
                                 : modelData.mesh === "lost" ? window.badColor : window.mutedColor
                        }
                        Label {
                            width: parent.width - 16
                            text: (modelData.seenUpBy.length ? qsTr("en ligne pour ") + modelData.seenUpBy.join(", ") : "")
                                + (modelData.seenUpBy.length && modelData.seenLostBy.length ? " ; " : "")
                                + (modelData.seenLostBy.length ? qsTr("perdu pour ") + modelData.seenLostBy.join(", ") : "")
                            color: window.mutedColor
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }

                    Label {
                        width: view.width * view.columns[3]
                        height: parent.height
                        leftPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        text: view.duration(modelData.uptime)
                    }

                    Label {
                        width: view.width * view.columns[4]
                        height: parent.height
                        leftPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        text: modelData.missed
                        color: modelData.missed > 0 ? window.warnColor : palette.text
                    }

                    // Âge du dernier document reçu par l'écran
                    Label {
                        width: view.width * view.columns[5]
                        height: parent.height
                        leftPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        text: modelData.dataAgeMs < 0 ? qsTr("jamais reçues")
                                                      : qsTr("il y a %1 s").arg(Math.round(modelData.dataAgeMs / 1000))
                        color: modelData.reachable ? palette.text : window.badColor
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                text: qsTr("En attente des nœuds…")
                color: window.mutedColor
            }
        }
    }
}
