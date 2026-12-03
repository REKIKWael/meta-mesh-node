SUMMARY = "Mesh node software switch: VLAN-aware bridge and port profiles (systemd-networkd)"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# br0 : le switch ; 70-port-* : profils de port, appliqués selon le nom de l'interface ;
# 61-bat0.* et bat0-trunk.conf : le maillage comme trunk entre les switchs des nœuds ;
# mesh-switch-mcast : IGMP snooping et querier par VLAN ;
# mesh-switch-qos et sa règle udev : qualité de service de chaque port
SRC_URI = " \
    file://60-br0.netdev \
    file://60-br0.network \
    file://70-port-commande.network \
    file://70-port-video.network \
    file://70-port-trunk.network \
    file://61-bat0.10.netdev \
    file://61-bat0.20.netdev \
    file://70-port-maillage-10.network \
    file://70-port-maillage-20.network \
    file://bat0-trunk.conf \
    file://mesh-switch-mcast \
    file://mesh-switch-mcast.service \
    file://mesh-switch-qos \
    file://90-mesh-switch-qos.rules \
"
S = "${UNPACKDIR}"

inherit allarch systemd

SYSTEMD_SERVICE:${PN} = "mesh-switch-mcast.service"

do_install() {
    install -d ${D}${systemd_unitdir}/network
    install -m 0644 ${S}/60-br0.netdev ${S}/60-br0.network \
        ${S}/70-port-commande.network ${S}/70-port-video.network ${S}/70-port-trunk.network \
        ${S}/61-bat0.10.netdev ${S}/61-bat0.20.netdev \
        ${S}/70-port-maillage-10.network ${S}/70-port-maillage-20.network \
        ${D}${systemd_unitdir}/network/
    # Fichier complémentaire (drop-in) de 50-bat0.network, livré par mesh-network-config
    install -D -m 0644 ${S}/bat0-trunk.conf ${D}${systemd_unitdir}/network/50-bat0.network.d/60-trunk.conf
    install -D -m 0755 ${S}/mesh-switch-mcast ${D}${sbindir}/mesh-switch-mcast
    install -D -m 0644 ${S}/mesh-switch-mcast.service ${D}${systemd_system_unitdir}/mesh-switch-mcast.service
    install -D -m 0755 ${S}/mesh-switch-qos ${D}${sbindir}/mesh-switch-qos
    install -D -m 0644 ${S}/90-mesh-switch-qos.rules ${D}${nonarch_base_libdir}/udev/rules.d/90-mesh-switch-qos.rules
}

FILES:${PN} += "${systemd_unitdir}/network/"

# bridge vlan global, ip link ... type bridge, tc : outils complets d'iproute2
RDEPENDS:${PN} = "iproute2-bridge iproute2-ip iproute2-tc"
