SUMMARY = "Mesh node status daemon for the supervision screen (C++20 / Qt 6)"
DESCRIPTION = "Socket-activated daemon: answers each connection on TCP port \
4243 of the administration interface with one JSON document describing the \
node (meshd peers, BATMAN-adv originators, switch VLANs, multicast \
subscriptions and port counters), then closes it. Read-only."
HOMEPAGE = "https://github.com/REKIKWael/meta-mesh-node"
SECTION = "net"

LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# Sources dans files/mesh-statusd/ (CMakeLists.txt, src/ et tests/),
# unités systemd dans files/
SRC_URI = " \
    file://mesh-statusd \
    file://mesh-status.socket \
    file://mesh-status.service \
"
S = "${UNPACKDIR}/mesh-statusd"

# qtbase : Qt Core et Qt Network de la cible ; qt6-cmake : cmake et les outils de Qt
DEPENDS = "qtbase"
inherit qt6-cmake systemd

# Le socket est activé quand eth0 apparaît ; il lance le service à la première connexion
SYSTEMD_SERVICE:${PN} = "mesh-status.socket"

do_install:append() {
    install -D -m 0644 ${UNPACKDIR}/mesh-status.socket ${D}${systemd_system_unitdir}/mesh-status.socket
    install -D -m 0644 ${UNPACKDIR}/mesh-status.service ${D}${systemd_system_unitdir}/mesh-status.service
}

FILES:${PN} += "${systemd_system_unitdir}/mesh-status.service"

# batctl : tables de BATMAN-adv ; bridge et ip : switch et ports, en JSON
RDEPENDS:${PN} = "batctl iproute2-bridge iproute2-ip"
