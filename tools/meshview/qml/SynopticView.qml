import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

// Synoptique : chaque nœud est dessiné comme son switch br0, entouré des
// équipements branchés sur ses ports. Les nœuds occupent les coins, dans l'ordre
// des identifiants : le premier en haut à gauche, puis dans le sens des aiguilles
// d'une montre ; au-delà de quatre, au centre. Les liens du maillage relient les
// panneaux, colorés selon leur qualité (tq de BATMAN-adv).
Item {
    id: syn
    property var nodes: []
    property var links: []
    property int selectedId: -1
    signal nodeSelected(int id)

    // Dimensions d'un panneau, avant mise à l'échelle
    // Les cases des équipements sont assez larges pour une adresse IPv6 complète
    readonly property real panelWidth: 448
    readonly property real pad: 12
    readonly property real headerHeight: 40
    readonly property real deviceWidth: 166
    readonly property real deviceHeight: 68
    readonly property real rowGap: 8
    readonly property real switchWidth: 64

    readonly property var sorted: nodes.slice().sort((a, b) => a.id - b.id)
    // Ports de chaque nœud, relus à chaque publication (toutes les secondes)
    readonly property var details: {
        supervisor.nodes
        const byId = {}
        for (const n of nodes)
            byId[n.id] = supervisor.nodeDetail(n.id)
        return byId
    }

    function nodeById(id) {
        for (const n of nodes)
            if (n.id === id) return n
        return null
    }
    function nodeColor(n) {
        if (!n) return window.mutedColor
        if (n.mesh === "lost") return window.badColor
        if (n.mesh === "up") return n.reachable ? window.okColor : window.warnColor
        return window.mutedColor
    }
    function healthy(n) { return n && n.mesh === "up" && n.reachable }
    function linkQuality(l) {
        const known = [l.tqAB, l.tqBA].filter(t => t >= 0)
        return known.length ? Math.min(...known) : -1
    }
    function qualityColor(q) {
        return q >= 200 ? window.okColor : q >= 120 ? window.warnColor : q >= 0 ? window.badColor : window.mutedColor
    }

    // Équipements : sources (caméras, calculateur) à gauche, postes à droite
    function devices(id) {
        const d = details[id]
        return d ? d.ports.filter(p => p.role !== "maillage") : []
    }
    function leftDevices(id) { return devices(id).filter(p => p.role !== "trunk") }
    function rightDevices(id) { return devices(id).filter(p => p.role === "trunk") }
    function rows(id) { return Math.max(3, leftDevices(id).length, rightDevices(id).length) }
    function contentHeight(id) { return rows(id) * deviceHeight + (rows(id) - 1) * rowGap }
    function panelHeight(id) { return headerHeight + contentHeight(id) + pad }

    // Adresse IPv6 (ULA) du nœud sur bat0, lue sur le nœud ; vide s'il ne l'envoie pas
    function nodeIpv6(id) {
        const d = details[id]
        const a = d ? d.addresses.find(x => x.family === "inet6" && x.scope === "global") : undefined
        return a ? a.local : ""
    }
    // Adresses IPv6 d'un équipement, sans la longueur du préfixe (/64 pour tout le VLAN)
    function deviceIpv6(port) {
        return port.addresses.filter(a => a.includes(":")).map(a => a.split("/")[0])
    }

    function deviceKind(role) {
        return role === "vidéo" ? qsTr("caméra") : role === "commande" ? qsTr("calculateur")
             : role === "trunk" ? qsTr("poste") : role
    }
    function trafficText(p) {
        if (!p.up)
            return qsTr("port coupé")
        if (p.rxRate < 0 && p.txRate < 0)
            return qsTr("mesure…")
        const sent = Math.max(p.rxRate, 0)       // reçu par le switch : émis par l'équipement
        const received = Math.max(p.txRate, 0)
        if (sent === 0 && received === 0)
            return qsTr("aucun trafic")
        return sent >= received ? qsTr("émet ") + window.formatRate(sent)
                                : qsTr("reçoit ") + window.formatRate(received)
    }

    // Rectangle du panneau d'un nœud, dans le repère du canevas
    function panelRect(id) {
        const i = sorted.findIndex(n => n.id === id)
        const w = panelWidth, h = panelHeight(id)
        const W = canvas.width, H = canvas.height
        if (i === 0) return {x: 0, y: 0, w: w, h: h}
        if (i === 1) return {x: W - w, y: 0, w: w, h: h}
        if (i === 2) return {x: W - w, y: H - h, w: w, h: h}
        if (i === 3) return {x: 0, y: H - h, w: w, h: h}
        const extra = sorted.length - 4, k = i - 4
        const total = extra * h + (extra - 1) * 12
        return {x: (W - w) / 2, y: (H - total) / 2 + k * (h + 12), w: w, h: h}
    }
    // Lien entre deux panneaux : segment entre leurs centres, coupé à leurs bords
    function segment(a, b) {
        const ra = panelRect(a), rb = panelRect(b)
        const ax = ra.x + ra.w / 2, ay = ra.y + ra.h / 2
        const bx = rb.x + rb.w / 2, by = rb.y + rb.h / 2
        const dx = bx - ax, dy = by - ay
        const exit = (r) => Math.min(dx !== 0 ? r.w / 2 / Math.abs(dx) : Infinity,
                                     dy !== 0 ? r.h / 2 / Math.abs(dy) : Infinity)
        const ta = exit(ra), tb = exit(rb)
        if (ta + tb >= 1)
            return null                             // panneaux qui se touchent
        return {x1: ax + ta * dx, y1: ay + ta * dy, x2: bx - tb * dx, y2: by - tb * dy}
    }

    RowLayout {
        anchors.fill: parent
        spacing: 12

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#10151b"
            radius: 6
            border.color: palette.mid

            Item {
                id: area
                anchors.fill: parent
                anchors.margins: 16

                // Réduit l'ensemble si la fenêtre est trop petite pour deux panneaux
                // par côté et la place des liens entre eux
                readonly property real k: Math.min(1, width / (2 * syn.panelWidth + 140),
                                                      height / (2 * syn.panelHeight(-1) + 120))

                Item {
                    id: canvas
                    width: area.width / area.k
                    height: area.height / area.k
                    scale: area.k
                    transformOrigin: Item.TopLeft

                    // Liens du maillage : sous les panneaux
                    Repeater {
                        model: syn.links
                        delegate: Item {
                            id: link
                            required property var modelData
                            readonly property var na: syn.nodeById(modelData.a)
                            readonly property var nb: syn.nodeById(modelData.b)
                            readonly property var seg: na && nb ? syn.segment(modelData.a, modelData.b) : null
                            readonly property int quality: syn.linkQuality(modelData)
                            readonly property bool degraded: !syn.healthy(na) || !syn.healthy(nb)
                            visible: seg !== null

                            Shape {
                                ShapePath {
                                    strokeColor: link.degraded ? window.badColor : syn.qualityColor(link.quality)
                                    strokeWidth: 4
                                    strokeStyle: link.degraded ? ShapePath.DashLine : ShapePath.SolidLine
                                    dashPattern: [3, 3]
                                    fillColor: "transparent"
                                    capStyle: ShapePath.RoundCap
                                    startX: link.seg ? link.seg.x1 : 0
                                    startY: link.seg ? link.seg.y1 : 0
                                    PathLine { x: link.seg ? link.seg.x2 : 0; y: link.seg ? link.seg.y2 : 0 }
                                }
                            }

                            // Qualité dans chaque sens, au milieu du lien
                            Rectangle {
                                x: link.seg ? (link.seg.x1 + link.seg.x2) / 2 - width / 2 : 0
                                y: link.seg ? (link.seg.y1 + link.seg.y2) / 2 - height / 2 : 0
                                width: tqLabel.implicitWidth + 12
                                height: tqLabel.implicitHeight + 6
                                radius: 4
                                color: "#1b2027"
                                border.color: palette.mid
                                Label {
                                    id: tqLabel
                                    anchors.centerIn: parent
                                    font.pixelSize: 11
                                    text: (link.modelData.tqAB >= 0 ? link.modelData.tqAB : "?") + " ⇄ "
                                        + (link.modelData.tqBA >= 0 ? link.modelData.tqBA : "?")
                                    color: link.degraded ? window.badColor : syn.qualityColor(link.quality)
                                }
                            }
                        }
                    }

                    // Un panneau par nœud : son switch et ses équipements
                    Repeater {
                        model: syn.sorted
                        delegate: Rectangle {
                            id: panel
                            required property var modelData
                            readonly property var rect: syn.panelRect(modelData.id)
                            readonly property var sources: syn.leftDevices(modelData.id)
                            readonly property var stations: syn.rightDevices(modelData.id)
                            readonly property var ports: syn.details[modelData.id] ? syn.details[modelData.id].ports : []
                            readonly property real contentTop: syn.headerHeight
                            readonly property real switchHeight: 30 + Math.ceil(Math.max(ports.length, 1) / 4) * 14
                            readonly property real switchX: (width - syn.switchWidth) / 2
                            readonly property real switchY: contentTop + (syn.contentHeight(modelData.id) - switchHeight) / 2

                            x: rect.x
                            y: rect.y
                            width: rect.w
                            height: rect.h
                            radius: 8
                            color: "#161b22"
                            border.color: syn.nodeColor(modelData)
                            border.width: 2

                            // Sélection
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: -6
                                radius: 12
                                color: "transparent"
                                border.color: palette.highlight
                                border.width: 3
                                visible: panel.modelData.id === syn.selectedId
                            }

                            // En-tête : nom, adresse et état du nœud
                            Row {
                                x: syn.pad
                                y: 10
                                spacing: 10
                                Label {
                                    text: panel.modelData.name
                                    font.pixelSize: 15
                                    font.bold: true
                                }
                                Label {
                                    anchors.baseline: parent.children[0].baseline
                                    text: syn.nodeIpv6(panel.modelData.id)
                                    font.family: "monospace"
                                    font.pixelSize: 12
                                    color: window.mutedColor
                                }
                            }
                            Label {
                                anchors.right: parent.right
                                anchors.rightMargin: syn.pad
                                y: 12
                                readonly property var n: panel.modelData
                                // Le plus grave d'abord : perdu dans le maillage, puis injoignable
                                text: n.mesh === "lost" ? qsTr("● perdu dans le maillage")
                                    : !n.reachable ? qsTr("● injoignable par l'écran")
                                    : n.mesh === "up" ? qsTr("● en ligne") : qsTr("● état inconnu")
                                color: syn.nodeColor(n)
                                font.pixelSize: 12
                            }

                            // Contenu, estompé quand le nœud ne répond plus à l'écran
                            Item {
                                anchors.fill: parent
                                opacity: panel.modelData.reachable ? 1 : 0.45

                                // Fils entre le switch et chaque équipement
                                Repeater {
                                    model: panel.sources.concat(panel.stations)
                                    Shape {
                                        id: wire
                                        required property var modelData
                                        required property int index
                                        readonly property bool onLeft: index < panel.sources.length
                                        readonly property int row: onLeft ? index : index - panel.sources.length
                                        readonly property int count: onLeft ? panel.sources.length : panel.stations.length
                                        readonly property bool busy: modelData.rxRate > 0 || modelData.txRate > 0
                                        ShapePath {
                                            strokeColor: wire.modelData.up ? window.roleColor(wire.modelData.role) : window.badColor
                                            strokeWidth: wire.busy ? 3 : 2
                                            strokeStyle: wire.modelData.up ? ShapePath.SolidLine : ShapePath.DashLine
                                            dashPattern: [3, 3]
                                            fillColor: "transparent"
                                            startX: wire.onLeft ? panel.switchX : panel.switchX + syn.switchWidth
                                            startY: panel.switchY + (wire.row + 1) * panel.switchHeight / (wire.count + 1)
                                            PathLine {
                                                x: wire.onLeft ? syn.pad + syn.deviceWidth : panel.width - syn.pad - syn.deviceWidth
                                                y: panel.contentTop + wire.row * (syn.deviceHeight + syn.rowGap) + syn.deviceHeight / 2
                                            }
                                        }
                                    }
                                }

                                // Le switch br0, avec un voyant par port
                                Rectangle {
                                    x: panel.switchX
                                    y: panel.switchY
                                    width: syn.switchWidth
                                    height: panel.switchHeight
                                    radius: 5
                                    color: "#232a33"
                                    border.color: palette.mid
                                    visible: panel.ports.length > 0
                                    Label {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        y: 5
                                        text: qsTr("switch")
                                        font.pixelSize: 11
                                        font.bold: true
                                    }
                                    Grid {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        y: 24
                                        columns: 4
                                        spacing: 4
                                        Repeater {
                                            model: panel.ports
                                            Rectangle {
                                                required property var modelData
                                                width: 10
                                                height: 10
                                                radius: 2
                                                color: modelData.up ? window.roleColor(modelData.role) : window.badColor
                                            }
                                        }
                                    }
                                }

                                // Équipements
                                Repeater {
                                    model: panel.sources.concat(panel.stations)
                                    Rectangle {
                                        id: device
                                        required property var modelData
                                        required property int index
                                        readonly property bool onLeft: index < panel.sources.length
                                        readonly property int row: onLeft ? index : index - panel.sources.length
                                        readonly property bool busy: modelData.rxRate > 0 || modelData.txRate > 0
                                        x: onLeft ? syn.pad : panel.width - syn.pad - syn.deviceWidth
                                        y: panel.contentTop + row * (syn.deviceHeight + syn.rowGap)
                                        width: syn.deviceWidth
                                        height: syn.deviceHeight
                                        radius: 5
                                        color: "#1d232b"
                                        border.color: modelData.up ? window.roleColor(modelData.role) : window.badColor
                                        border.width: 1.5

                                        // Nom et type, puis adresses, puis trafic
                                        Label {
                                            x: 8
                                            y: 5
                                            text: device.modelData.device
                                            font.pixelSize: 12
                                            font.bold: true
                                        }
                                        Label {
                                            anchors.right: parent.right
                                            anchors.rightMargin: 6
                                            y: 6
                                            text: syn.deviceKind(device.modelData.role)
                                            color: window.roleColor(device.modelData.role)
                                            font.pixelSize: 10
                                        }
                                        Column {
                                            x: 8
                                            y: 22
                                            Repeater {
                                                model: syn.deviceIpv6(device.modelData)
                                                Label {
                                                    required property string modelData
                                                    text: modelData
                                                    font.family: "monospace"
                                                    font.pixelSize: 10
                                                    color: palette.text
                                                }
                                            }
                                        }
                                        Label {
                                            x: 8
                                            anchors.bottom: parent.bottom
                                            anchors.bottomMargin: 4
                                            text: syn.trafficText(device.modelData)
                                            color: !device.modelData.up ? window.badColor
                                                 : device.busy ? window.infoColor : window.mutedColor
                                            font.pixelSize: 10
                                        }
                                    }
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                visible: panel.ports.length === 0
                                text: qsTr("Pas encore de données de ce nœud")
                                color: window.mutedColor
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: syn.nodeSelected(panel.modelData.id)
                            }
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: syn.nodes.length === 0
                text: qsTr("En attente des nœuds…")
                color: window.mutedColor
            }
        }

        // Détails du nœud choisi et légende
        Rectangle {
            Layout.preferredWidth: 300
            Layout.fillHeight: true
            color: palette.base
            radius: 6
            border.color: palette.mid

            readonly property var node: syn.nodeById(syn.selectedId)

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8

                Label {
                    text: parent.parent.node ? parent.parent.node.name : qsTr("Cliquez sur un nœud")
                    font.pixelSize: 22
                    font.bold: true
                    color: parent.parent.node ? palette.text : window.mutedColor
                }
                Label {
                    readonly property var n: parent.parent.node
                    visible: n !== null
                    text: !n ? "" : n.mesh === "lost" ? qsTr("● perdu dans le maillage")
                                 : n.mesh === "up" ? qsTr("● en ligne dans le maillage") : qsTr("● état inconnu")
                    color: syn.nodeColor(n)
                }
                Label {
                    readonly property var n: parent.parent.node
                    visible: n !== null
                    text: !n ? "" : n.reachable ? qsTr("joignable par l'écran")
                                                : qsTr("injoignable par l'écran") + (n.screenError ? " : " + n.screenError : "")
                    color: n && n.reachable ? palette.text : window.warnColor
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Label {
                    visible: parent.parent.node !== null
                    text: qsTr("Voisins directs")
                    font.bold: true
                    color: window.mutedColor
                    Layout.topMargin: 6
                }
                Repeater {
                    model: syn.links.filter(l => l.a === syn.selectedId || l.b === syn.selectedId)
                    Label {
                        required property var modelData
                        readonly property bool fromA: modelData.a === syn.selectedId
                        readonly property int other: fromA ? modelData.b : modelData.a
                        readonly property int out: fromA ? modelData.tqAB : modelData.tqBA
                        readonly property int back: fromA ? modelData.tqBA : modelData.tqAB
                        text: "node-" + other + " : tq " + (out >= 0 ? out : "?") + qsTr(" à l'aller, ")
                              + (back >= 0 ? back : "?") + qsTr(" au retour")
                        color: syn.qualityColor(syn.linkQuality(modelData))
                    }
                }

                Label {
                    visible: parent.parent.node !== null
                    text: qsTr("Position simulée")
                    font.bold: true
                    color: window.mutedColor
                    Layout.topMargin: 6
                }
                Label {
                    readonly property var n: parent.parent.node
                    visible: n !== null
                    text: n && n.hasPosition ? n.lat.toFixed(5) + " N, " + n.lon.toFixed(5) + " E" : qsTr("inconnue")
                }

                Item { Layout.fillHeight: true }

                // Légende
                Label { text: qsTr("Légende"); font.bold: true; color: window.mutedColor }
                Repeater {
                    model: [
                        [window.okColor, qsTr("en ligne · lien tq ≥ 200")],
                        [window.warnColor, qsTr("injoignable par l'écran · lien tq 120 à 199")],
                        [window.badColor, qsTr("perdu · lien tq < 120 · port coupé")],
                        [window.roleColor("vidéo"), qsTr("caméra : source vidéo, VLAN 20")],
                        [window.roleColor("commande"), qsTr("calculateur : commande, VLAN 10")],
                        [window.roleColor("trunk"), qsTr("poste : trunk, VLAN 10 et 20")],
                    ]
                    RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 6
                        Rectangle { width: 10; height: 10; radius: 2; color: modelData[0] }
                        Label {
                            Layout.fillWidth: true
                            text: modelData[1]
                            font.pixelSize: 11
                            color: window.mutedColor
                            wrapMode: Text.WordWrap
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Pointillés : extrémité ou port en défaut. tq : qualité du lien selon BATMAN-adv (0 à 255), dans chaque sens. Fil épais : trafic en cours.")
                    font.pixelSize: 11
                    color: window.mutedColor
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
