SUMMARY = "Mesh node network configuration: BATMAN-adv over the mesh links (systemd-networkd)"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = " \
    file://50-bat0.netdev \
    file://50-bat0.network \
    file://50-mesh-link.network \
"
S = "${UNPACKDIR}"

inherit allarch

do_install() {
    install -d ${D}${systemd_unitdir}/network
    install -m 0644 ${S}/50-bat0.netdev ${S}/50-bat0.network ${S}/50-mesh-link.network \
        ${D}${systemd_unitdir}/network/
}

FILES:${PN} += "${systemd_unitdir}/network/"
