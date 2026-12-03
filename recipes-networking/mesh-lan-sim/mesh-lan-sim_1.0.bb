SUMMARY = "Simulated equipment on the mesh node switch (development only)"
DESCRIPTION = "At boot, creates network namespaces connected to the switch br0 \
by veth pairs: two video sources and a control computer on access ports, \
three display stations on trunk ports."
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = " \
    file://mesh-lan-sim \
    file://mesh-lan-sim.service \
"
S = "${UNPACKDIR}"

inherit allarch systemd

SYSTEMD_SERVICE:${PN} = "mesh-lan-sim.service"

do_install() {
    install -D -m 0755 ${S}/mesh-lan-sim ${D}${sbindir}/mesh-lan-sim
    install -D -m 0644 ${S}/mesh-lan-sim.service ${D}${systemd_system_unitdir}/mesh-lan-sim.service
}

# ip netns, ip link ... type veth/vlan : l'outil ip complet d'iproute2
RDEPENDS:${PN} = "iproute2-ip"
