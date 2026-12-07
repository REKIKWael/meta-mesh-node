import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Switch br0 du nœud choisi : ports, VLAN, débits et abonnements multicast
Item {
    id: view
    property var nodes: []
    property int selectedId: 1
    signal nodeSelected(int id)

    // nodeDetail() n'est pas une propriété : la lecture de supervisor.nodes
    // réévalue la liaison à chaque publication (toutes les secondes)
    readonly property var detail: { supervisor.nodes; return supervisor.nodeDetail(view.selectedId) }
    readonly property var node: nodes.find(n => n.id === view.selectedId)
    // Le nœud ne répond plus : on montre ses dernières données, estompées
    readonly property bool stale: node !== undefined && !node.reachable
    readonly property var sortedNodes: nodes.slice().sort((a, b) => a.id - b.id)
    readonly property real maxRate: Math.max(125000,
        ...detail.ports.map(p => Math.max(p.rxRate, p.txRate)))     // 1 Mbit/s au moins

    readonly property var groups: {
        // Abonnements regroupés par groupe et VLAN
        const byKey = {}
        for (const s of detail.subscriptions) {
            const key = s.group + "/" + s.vlan
            if (!byKey[key])
                byKey[key] = {group: s.group, vlan: s.vlan, ports: []}
            byKey[key].ports.push(s.port)
        }
        return Object.values(byKey).sort((a, b) => a.group.localeCompare(b.group, undefined, {numeric: true}))
    }

    function roleColor(role) {
        return role === "commande" ? "#c084fc" : role === "vidéo" ? "#38bdf8"
             : role === "trunk" ? "#2dd4bf" : "#94a3b8"
    }
    function formatRate(bytesPerSecond) {
        if (bytesPerSecond < 0)
            return qsTr("mesure…")
        const bits = bytesPerSecond * 8
        if (bits >= 1e6)
            return (bits / 1e6).toFixed(1).replace(".", ",") + " Mbit/s"
        if (bits >= 1e3)
            return Math.round(bits / 1e3) + " kbit/s"
        return Math.round(bits) + " bit/s"
    }
    function vlanText(port) {
        if (port.vlans.length === 0)
            return "—"
        if (port.name.startsWith("bat0."))
            return qsTr("%1, étiqueté dans bat0").arg(port.vlans.join(", "))
        if (port.pvid > 0 && port.vlans.length === 1 && port.vlans[0] === port.pvid)
            return qsTr("%1 sans étiquette").arg(port.pvid)
        return qsTr("%1 étiquetés").arg(port.vlans.join(", "))
    }
    function portLabel(name) {
        if (name.startsWith("bat0."))
            return qsTr("via le maillage (%1)").arg(name)
        const dash = name.indexOf("-")
        return dash > 0 ? name.slice(dash + 1) + " (" + name + ")" : name
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // Choix du nœud, commun aux autres vues
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Label { text: qsTr("Nœud :"); color: window.mutedColor }
            Repeater {
                model: view.sortedNodes
                Button {
                    required property var modelData
                    text: modelData.name
                    highlighted: modelData.id === view.selectedId
                    onClicked: view.nodeSelected(modelData.id)
                }
            }
            Item { Layout.fillWidth: true }
            Label {
                visible: view.stale && view.detail.ports.length > 0
                text: view.node ? qsTr("Données d'il y a %1 s : %2 ne répond plus à l'écran")
                                  .arg(Math.round(view.node.dataAgeMs / 1000)).arg(view.node.name) : ""
                color: window.warnColor
                font.bold: true
            }
        }

        Label {
            text: qsTr("Ports du switch br0")
            font.bold: true
            font.pixelSize: 15
        }

        // En-tête du tableau des ports
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            spacing: 12
            Repeater {
                model: [[qsTr("Port"), 120], [qsTr("Équipement"), 150], [qsTr("Rôle"), 90],
                        [qsTr("VLAN"), 130], [qsTr("État"), 60]]
                Label {
                    required property var modelData
                    Layout.preferredWidth: modelData[1]
                    text: modelData[0]
                    color: window.mutedColor
                    font.pixelSize: 12
                }
            }
            Label { Layout.preferredWidth: 230; text: qsTr("Entrant (équipement → switch)"); color: window.mutedColor; font.pixelSize: 12 }
            Label { Layout.preferredWidth: 230; text: qsTr("Sortant (switch → équipement)"); color: window.mutedColor; font.pixelSize: 12 }
            Item { Layout.fillWidth: true }
        }

        ListView {
            id: portList
            opacity: view.stale ? 0.45 : 1
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, view.height * 0.55)
            clip: true
            spacing: 3
            model: view.detail.ports
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                required property var modelData
                width: portList.width
                height: 34
                radius: 4
                color: palette.base

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 12

                    Label { Layout.preferredWidth: 120; text: modelData.name; font.family: "monospace" }
                    Label { Layout.preferredWidth: 150; text: modelData.device; elide: Text.ElideRight }
                    Item {
                        Layout.preferredWidth: 90
                        Layout.preferredHeight: 22
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: roleText.implicitWidth + 14
                            height: 20
                            radius: 10
                            color: "transparent"
                            border.color: view.roleColor(modelData.role)
                            Label {
                                id: roleText
                                anchors.centerIn: parent
                                text: modelData.role
                                color: view.roleColor(modelData.role)
                                font.pixelSize: 12
                            }
                        }
                    }
                    Label { Layout.preferredWidth: 130; text: view.vlanText(modelData) }
                    Label {
                        Layout.preferredWidth: 60
                        text: modelData.up ? qsTr("actif") : qsTr("coupé")
                        color: modelData.up ? window.okColor : window.badColor
                        font.bold: !modelData.up
                    }
                    Repeater {
                        model: [modelData.rxRate, modelData.txRate]
                        RowLayout {
                            required property var modelData
                            Layout.preferredWidth: 230
                            spacing: 8
                            Rectangle {
                                Layout.preferredWidth: 90
                                Layout.preferredHeight: 8
                                radius: 4
                                color: palette.mid
                                Rectangle {
                                    width: modelData > 0 ? Math.max(3, parent.width * Math.min(1, modelData / view.maxRate)) : 0
                                    height: parent.height
                                    radius: 4
                                    color: window.infoColor
                                }
                            }
                            Label {
                                Layout.preferredWidth: 130
                                text: view.formatRate(modelData)
                                color: modelData > 0 ? palette.text : window.mutedColor
                                font.pixelSize: 12
                            }
                        }
                    }
                    Item { Layout.fillWidth: true }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: portList.count === 0
                text: qsTr("Pas encore de données de ce nœud")
                color: window.mutedColor
            }
        }

        Label {
            Layout.topMargin: 6
            text: qsTr("Flux multicast (IGMP snooping)")
            font.bold: true
            font.pixelSize: 15
        }

        ListView {
            id: groupList
            opacity: view.stale ? 0.45 : 1
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 3
            model: view.groups
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                required property var modelData
                width: groupList.width
                height: Math.max(34, chips.implicitHeight + 12)
                radius: 4
                color: palette.base

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 12
                    Label { Layout.preferredWidth: 120; text: modelData.group; font.family: "monospace" }
                    Label { Layout.preferredWidth: 80; text: qsTr("VLAN %1").arg(modelData.vlan); color: window.mutedColor }
                    Label { text: qsTr("envoyé vers"); color: window.mutedColor }
                    Flow {
                        id: chips
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: modelData.ports
                            Rectangle {
                                required property string modelData
                                width: chipText.implicitWidth + 16
                                height: 22
                                radius: 11
                                color: palette.alternateBase
                                border.color: modelData.startsWith("bat0.") ? "#94a3b8" : "#38bdf8"
                                Label {
                                    id: chipText
                                    anchors.centerIn: parent
                                    text: view.portLabel(modelData)
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: groupList.count === 0
                text: view.detail.ports.length > 0 ? qsTr("Aucun abonnement multicast sur ce nœud") : ""
                color: window.mutedColor
            }
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Débits calculés par l'écran entre deux relevés des compteurs (ip -s link, toutes les 5 s au plus). « Via le maillage » : des abonnés sont sur un autre nœud, le flux traverse le maillage.")
            color: window.mutedColor
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }
    }
}
