SUMMARY = "Mesh node daemon (C++20 / Qt 6)"
DESCRIPTION = "Daemon of the mesh node: discovery of the other nodes and \
exchanges between nodes, without a central server."
HOMEPAGE = "https://github.com/REKIKWael/meta-mesh-node"
SECTION = "net"

LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# Sources dans files/meshd/ (CMakeLists.txt et src/), copiées telles quelles,
# et configuration par défaut dans files/meshd.conf
SRC_URI = " \
    file://meshd \
    file://meshd.conf \
"
S = "${UNPACKDIR}/meshd"

# qtbase : bibliothèques Qt de la cible (Qt Core pour l'instant).
# qt6-cmake : classe cmake, plus qtbase-native (moc et autres outils de Qt
# qui tournent sur le PC pendant la compilation).
DEPENDS = "qtbase"
inherit qt6-cmake

do_install:append() {
    install -D -m 0644 ${UNPACKDIR}/meshd.conf ${D}${sysconfdir}/meshd.conf
}

# Configuration préservée lors d'une mise à jour du paquet (comme pour iotd)
CONFFILES:${PN} = "${sysconfdir}/meshd.conf"
