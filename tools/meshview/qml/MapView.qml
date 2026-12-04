import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

// Carte du maillage : nœuds à leur position simulée, liens entre voisins directs
// colorés selon leur qualité (tq de BATMAN-adv), détails du nœud choisi
Item {
    id: map
    property var nodes: []
    property var links: []
    property int selectedId: -1
    signal nodeSelected(int id)

    // Cadre en degrés : élargi quand un nœud en sort, jamais rétréci, pour que la
    // carte ne saute pas pendant que les nœuds bougent
    property real minLat: 0
    property real maxLat: 0
    property real minLon: 0
    property real maxLon: 0
    property bool framed: false
    readonly property real margin: 0.002            // environ 220 m autour des nœuds

    onNodesChanged: {
        const placed = nodes.filter(n => n.hasPosition)
        for (const n of placed) {
            if (!framed) {
                minLat = n.lat - margin; maxLat = n.lat + margin
                minLon = n.lon - margin; maxLon = n.lon + margin
                framed = true
                continue
            }
            if (n.lat - margin < minLat) minLat = n.lat - margin
            if (n.lat + margin > maxLat) maxLat = n.lat + margin
            if (n.lon - margin < minLon) minLon = n.lon - margin
            if (n.lon + margin > maxLon) maxLon = n.lon + margin
        }
    }

    // Projection locale : un degré de longitude vaut cos(latitude) degré de latitude
    readonly property real midLat: (minLat + maxLat) / 2
    readonly property real midLon: (minLon + maxLon) / 2
    readonly property real kLon: Math.cos(midLat * Math.PI / 180)
    readonly property real pxPerDeg: Math.min(area.width / Math.max((maxLon - minLon) * kLon, 1e-9),
                                              area.height / Math.max(maxLat - minLat, 1e-9))
    readonly property real metersPerPx: 111320 / pxPerDeg
    function px(lon) { return area.width / 2 + (lon - midLon) * kLon * pxPerDeg }
    function py(lat) { return area.height / 2 - (lat - midLat) * pxPerDeg }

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

    // Vrai si le segment (x1,y1)-(x2,y2) passe à moins de tol pixels d'un autre nœud
    // que ses deux extrémités : le lien sera alors tracé en arc, pour ne pas le cacher
    function passesNearOther(a, b, x1, y1, x2, y2, tol) {
        const dx = x2 - x1, dy = y2 - y1
        const len2 = dx * dx + dy * dy
        if (len2 === 0) return false
        for (const n of nodes) {
            if (n.id === a || n.id === b || !n.hasPosition) continue
            const px0 = px(n.lon), py0 = py(n.lat)
            const t = Math.max(0, Math.min(1, ((px0 - x1) * dx + (py0 - y1) * dy) / len2))
            if (Math.hypot(px0 - (x1 + t * dx), py0 - (y1 + t * dy)) < tol) return true
        }
        return false
    }
    function linkQuality(l) {
        const known = [l.tqAB, l.tqBA].filter(t => t >= 0)
        return known.length ? Math.min(...known) : -1
    }
    function qualityColor(q) {
        return q >= 200 ? window.okColor : q >= 120 ? window.warnColor : q >= 0 ? window.badColor : window.mutedColor
    }

    RowLayout {
        anchors.fill: parent
        spacing: 12

        // Zone de la carte
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#10151b"
            radius: 6
            border.color: palette.mid

            Item {
                id: area
                anchors.fill: parent
                anchors.margins: 48

                // Liens : sous les nœuds
                Repeater {
                    model: map.framed ? map.links : []
                    delegate: Item {
                        id: link
                        required property var modelData
                        readonly property var na: map.nodeById(modelData.a)
                        readonly property var nb: map.nodeById(modelData.b)
                        readonly property bool drawable: na !== null && nb !== null && na.hasPosition && nb.hasPosition
                        readonly property real x1: drawable ? map.px(na.lon) : 0
                        readonly property real y1: drawable ? map.py(na.lat) : 0
                        readonly property real x2: drawable ? map.px(nb.lon) : 0
                        readonly property real y2: drawable ? map.py(nb.lat) : 0
                        // Arc si le trait droit passerait sur un autre nœud : point de contrôle
                        // décalé perpendiculairement, du tiers de la longueur
                        readonly property real len: Math.hypot(x2 - x1, y2 - y1)
                        readonly property real bend: drawable && map.passesNearOther(modelData.a, modelData.b, x1, y1, x2, y2, 36)
                                                     ? 0.35 * len : 0
                        readonly property real cx: (x1 + x2) / 2 - (len > 0 ? (y2 - y1) / len * bend : 0)
                        readonly property real cy: (y1 + y2) / 2 + (len > 0 ? (x2 - x1) / len * bend : 0)
                        // Milieu de la courbe (Bézier quadratique, t = 0,5), pour l'étiquette
                        readonly property real midX: 0.25 * x1 + 0.5 * cx + 0.25 * x2
                        readonly property real midY: 0.25 * y1 + 0.5 * cy + 0.25 * y2
                        readonly property int quality: map.linkQuality(modelData)
                        readonly property bool degraded: !map.healthy(na) || !map.healthy(nb)
                        visible: drawable

                        Shape {
                            anchors.fill: parent
                            ShapePath {
                                strokeColor: link.degraded ? window.badColor : map.qualityColor(link.quality)
                                strokeWidth: 4
                                strokeStyle: link.degraded ? ShapePath.DashLine : ShapePath.SolidLine
                                dashPattern: [3, 3]
                                fillColor: "transparent"
                                capStyle: ShapePath.RoundCap
                                startX: link.x1
                                startY: link.y1
                                PathQuad { x: link.x2; y: link.y2; controlX: link.cx; controlY: link.cy }
                            }
                        }

                        // Qualité dans chaque sens, au milieu du lien
                        Rectangle {
                            x: link.midX - width / 2
                            y: link.midY - height / 2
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
                                color: link.degraded ? window.badColor : map.qualityColor(link.quality)
                            }
                        }
                    }
                }

                // Nœuds
                Repeater {
                    model: map.framed ? map.nodes.filter(n => n.hasPosition) : []
                    delegate: Item {
                        id: node
                        required property var modelData
                        x: map.px(modelData.lon) - width / 2
                        y: map.py(modelData.lat) - height / 2
                        width: 44
                        height: 44

                        Rectangle {
                            anchors.centerIn: parent
                            width: 56
                            height: 56
                            radius: 28
                            color: "transparent"
                            border.color: palette.highlight
                            border.width: 3
                            visible: node.modelData.id === map.selectedId
                        }
                        Rectangle {
                            anchors.fill: parent
                            radius: width / 2
                            color: map.nodeColor(node.modelData)
                            border.color: "#0f1216"
                            border.width: 3
                            Label {
                                anchors.centerIn: parent
                                text: node.modelData.id
                                font.pixelSize: 18
                                font.bold: true
                                color: "#0f1216"
                            }
                        }
                        Label {
                            anchors.top: parent.bottom
                            anchors.topMargin: 6
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: node.modelData.name
                            font.bold: true
                        }
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -8
                            cursorShape: Qt.PointingHandCursor
                            onClicked: map.nodeSelected(node.modelData.id)
                        }
                    }
                }
            }

            // Nord et échelle
            Label {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 12
                text: "N ↑"
                font.bold: true
                color: window.mutedColor
            }
            Column {
                visible: map.framed
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.margins: 12
                spacing: 2
                // Longueur ronde qui tient dans 160 px
                readonly property real meters: {
                    const steps = [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000]
                    let best = steps[0]
                    for (const s of steps)
                        if (s / map.metersPerPx <= 160) best = s
                    return best
                }
                Rectangle { width: parent.meters / map.metersPerPx; height: 4; color: window.mutedColor }
                Label {
                    text: parent.meters >= 1000 ? (parent.meters / 1000) + " km" : parent.meters + " m"
                    color: window.mutedColor
                    font.pixelSize: 11
                }
            }

            // Légende
            Column {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 12
                spacing: 3
                Repeater {
                    model: [
                        [window.okColor, qsTr("en ligne, joignable · lien tq ≥ 200")],
                        [window.warnColor, qsTr("injoignable par l'écran · lien tq 120 à 199")],
                        [window.badColor, qsTr("perdu · lien tq < 120 ; pointillés : extrémité en défaut")],
                    ]
                    Row {
                        required property var modelData
                        spacing: 6
                        Rectangle { width: 10; height: 10; radius: 5; color: modelData[0]; anchors.verticalCenter: parent.verticalCenter }
                        Label { text: modelData[1]; font.pixelSize: 11; color: window.mutedColor }
                    }
                }
                Label {
                    text: qsTr("tq : qualité du lien selon BATMAN-adv (0 à 255), dans chaque sens")
                    font.pixelSize: 11
                    color: window.mutedColor
                }
            }

            Label {
                anchors.centerIn: parent
                visible: !map.framed
                text: qsTr("En attente des positions des nœuds…")
                color: window.mutedColor
            }
        }

        // Détails du nœud choisi
        Rectangle {
            Layout.preferredWidth: 300
            Layout.fillHeight: true
            color: palette.base
            radius: 6
            border.color: palette.mid

            readonly property var node: map.nodeById(map.selectedId)

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10
                visible: parent.node !== null

                Label {
                    text: parent.parent.node ? parent.parent.node.name : ""
                    font.pixelSize: 22
                    font.bold: true
                }
                Label {
                    readonly property var n: parent.parent.node
                    text: !n ? "" : n.mesh === "lost" ? qsTr("● perdu dans le maillage")
                                 : n.mesh === "up" ? qsTr("● en ligne dans le maillage") : qsTr("● état inconnu")
                    color: map.nodeColor(n)
                }
                Label {
                    readonly property var n: parent.parent.node
                    text: !n ? "" : n.reachable ? qsTr("joignable par l'écran")
                                                : qsTr("injoignable par l'écran") + (n.screenError ? " : " + n.screenError : "")
                    color: n && n.reachable ? palette.text : window.warnColor
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Label { text: qsTr("Voisins directs"); font.bold: true; color: window.mutedColor; Layout.topMargin: 8 }
                Repeater {
                    model: map.links.filter(l => l.a === map.selectedId || l.b === map.selectedId)
                    Label {
                        required property var modelData
                        readonly property bool fromA: modelData.a === map.selectedId
                        readonly property int other: fromA ? modelData.b : modelData.a
                        readonly property int out: fromA ? modelData.tqAB : modelData.tqBA
                        readonly property int back: fromA ? modelData.tqBA : modelData.tqAB
                        text: "node-" + other + " : tq " + (out >= 0 ? out : "?") + qsTr(" à l'aller, ")
                              + (back >= 0 ? back : "?") + qsTr(" au retour")
                        color: map.qualityColor(map.linkQuality(modelData))
                    }
                }

                Label { text: qsTr("Position simulée"); font.bold: true; color: window.mutedColor; Layout.topMargin: 8 }
                Label {
                    readonly property var n: parent.parent.node
                    text: n && n.hasPosition ? n.lat.toFixed(5) + " N, " + n.lon.toFixed(5) + " E" : qsTr("inconnue")
                }
                Item { Layout.fillHeight: true }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 32
                visible: parent.node === null
                text: qsTr("Cliquez sur un nœud pour voir ses détails")
                color: window.mutedColor
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
