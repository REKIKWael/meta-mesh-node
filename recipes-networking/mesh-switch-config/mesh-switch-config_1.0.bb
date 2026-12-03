SUMMARY = "Mesh node software switch: VLAN-aware bridge and port profiles (systemd-networkd)"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# br0 : le switch ; 70-port-* : profils de port, appliqués selon le nom de l'interface
SRC_URI = " \
    file://60-br0.netdev \
    file://60-br0.network \
    file://70-port-commande.network \
    file://70-port-video.network \
    file://70-port-trunk.network \
"
S = "${UNPACKDIR}"

inherit allarch

do_install() {
    install -d ${D}${systemd_unitdir}/network
    install -m 0644 ${S}/60-br0.netdev ${S}/60-br0.network \
        ${S}/70-port-commande.network ${S}/70-port-video.network ${S}/70-port-trunk.network \
        ${D}${systemd_unitdir}/network/
}

FILES:${PN} += "${systemd_unitdir}/network/"
