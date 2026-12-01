SUMMARY = "Mesh node daemon (C++20 / Qt 6)"
DESCRIPTION = "Daemon of the mesh node: discovery of the other nodes and \
exchanges between nodes, without a central server."
HOMEPAGE = "https://github.com/REKIKWael/meta-mesh-node"
SECTION = "net"

LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# Sources dans files/meshd/ (CMakeLists.txt et src/), copiées telles quelles,
# configuration par défaut et service systemd dans files/
SRC_URI = " \
    file://meshd \
    file://meshd.conf \
    file://meshd.service \
"
S = "${UNPACKDIR}/meshd"

# qtbase : bibliothèques Qt de la cible (Qt Core pour l'instant).
# qt6-cmake : classe cmake, plus qtbase-native (moc et autres outils de Qt
# qui tournent sur le PC pendant la compilation).
DEPENDS = "qtbase"
inherit qt6-cmake systemd

SYSTEMD_SERVICE:${PN} = "meshd.service"
SYSTEMD_AUTO_ENABLE = "enable"

do_install:append() {
    install -D -m 0644 ${UNPACKDIR}/meshd.conf ${D}${sysconfdir}/meshd.conf
    install -D -m 0644 ${UNPACKDIR}/meshd.service ${D}${systemd_system_unitdir}/meshd.service
}

# Configuration préservée lors d'une mise à jour du paquet (comme pour iotd)
CONFFILES:${PN} = "${sysconfdir}/meshd.conf"
