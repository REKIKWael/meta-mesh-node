import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Fenêtre principale : bandeau de synthèse, puis un onglet par vue
ApplicationWindow {
    id: window
    width: 1200
    height: 760
    visible: true
    title: qsTr("meshview — supervision du maillage")

    // Thème sombre (style Fusion)
    palette.window: "#14181d"
    palette.windowText: "#e6e9ef"
    palette.base: "#1b2027"
    palette.alternateBase: "#20262e"
    palette.text: "#e6e9ef"
    palette.button: "#262d36"
    palette.buttonText: "#e6e9ef"
    palette.highlight: "#3b82f6"
    palette.highlightedText: "#ffffff"
    palette.mid: "#2c343e"
    palette.dark: "#0f1216"
    palette.light: "#323b46"
    palette.placeholderText: "#8a93a0"
    // Contrôles désactivés (bouton « Tout acquitter » sans alerte en attente)
    palette.disabled.buttonText: "#5b6470"
    palette.disabled.windowText: "#5b6470"
    palette.disabled.text: "#5b6470"

    // Couleurs d'état, communes à toutes les vues
    readonly property color okColor: "#22c55e"
    readonly property color warnColor: "#f59e0b"
    readonly property color badColor: "#ef4444"
    readonly property color mutedColor: "#8a93a0"
    readonly property color infoColor: "#60a5fa"

    // Couleur d'un rôle de port du switch, commune au synoptique et à la vue switch
    function roleColor(role) {
        return role === "commande" ? "#c084fc" : role === "vidéo" ? "#38bdf8"
             : role === "trunk" ? "#2dd4bf" : "#94a3b8"
    }
    // Débit en octets par seconde, affiché en bit/s ; négatif : pas encore mesuré
    function formatRate(bytesPerSecond) {
        if (bytesPerSecond < 0)
            return qsTr("mesure…")
        // Seuils sur les valeurs arrondies : 999,6 kbit/s s'affiche « 1,0 Mbit/s »
        const bits = bytesPerSecond * 8
        if (Math.round(bits / 1e3) >= 1000)
            return (bits / 1e6).toFixed(1).replace(".", ",") + " Mbit/s"
        if (Math.round(bits) >= 1000)
            return Math.round(bits / 1e3) + " kbit/s"
        return Math.round(bits) + " bit/s"
    }

    readonly property var nodes: supervisor.nodes
    property int selectedId: initialNode       // nœud choisi, commun à toutes les vues
    readonly property int reachableCount: nodes.filter(n => n.reachable).length
    readonly property int upCount: nodes.filter(n => n.mesh === "up").length
    readonly property int pendingAlerts: supervisor.alerts.filter(a => !a.acknowledged).length
    readonly property bool pendingCritical: supervisor.alerts.some(a => !a.acknowledged && a.level === "critical")

    header: ToolBar {
        background: Rectangle { color: "#0f1216" }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 24
            Label {
                text: qsTr("Supervision du maillage")
                font.pixelSize: 20
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            Label {
                text: qsTr("%1 nœuds en ligne dans le maillage").arg(window.upCount)
                color: window.upCount === window.nodes.length && window.nodes.length > 0 ? window.okColor : window.warnColor
            }
            Label {
                text: qsTr("%1 sur %2 joignables par l'écran").arg(window.reachableCount).arg(window.nodes.length)
                color: window.reachableCount === window.nodes.length && window.nodes.length > 0 ? window.okColor : window.warnColor
            }
            Label {
                visible: window.pendingAlerts > 0
                text: qsTr("%1 alerte(s) à acquitter").arg(window.pendingAlerts)
                color: window.pendingCritical ? window.badColor : window.warnColor
                font.bold: true
            }
            Label {
                text: qsTr("rafraîchi toutes les %1 s").arg(supervisor.intervalMs / 1000)
                color: window.mutedColor
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        TabBar {
            id: tabs
            Layout.fillWidth: true
            currentIndex: initialTab
            TabButton { text: qsTr("Synoptique") }
            TabButton { text: qsTr("Nœuds") }
            TabButton { text: qsTr("Switch et vidéo") }
            TabButton {
                text: window.pendingAlerts > 0 ? qsTr("Alertes (%1)").arg(window.pendingAlerts) : qsTr("Alertes")
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            SynopticView {
                nodes: window.nodes
                links: supervisor.links
                selectedId: window.selectedId
                onNodeSelected: id => window.selectedId = id
            }

            NodesView {
                nodes: window.nodes
                selectedId: window.selectedId
                onNodeSelected: id => window.selectedId = id
            }

            SwitchView {
                nodes: window.nodes
                selectedId: window.selectedId
                onNodeSelected: id => window.selectedId = id
            }

            AlertsView {
                alerts: supervisor.alerts
                onAcknowledgeRequested: supervisor.acknowledgeAlerts()
            }
        }
    }
}
