SUMMARY = "Mesh node software switch: VLAN-aware bridge and port profiles (systemd-networkd)"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# br0 : le switch ; 70-port-* : profils de port, appliqués selon le nom de l'interface ;
# 61-bat0.* et bat0-trunk.conf : le maillage comme trunk entre les switchs des nœuds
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
"
S = "${UNPACKDIR}"

inherit allarch

do_install() {
    install -d ${D}${systemd_unitdir}/network
    install -m 0644 ${S}/60-br0.netdev ${S}/60-br0.network \
        ${S}/70-port-commande.network ${S}/70-port-video.network ${S}/70-port-trunk.network \
        ${S}/61-bat0.10.netdev ${S}/61-bat0.20.netdev \
        ${S}/70-port-maillage-10.network ${S}/70-port-maillage-20.network \
        ${D}${systemd_unitdir}/network/
    # Fichier complémentaire (drop-in) de 50-bat0.network, livré par mesh-network-config
    install -D -m 0644 ${S}/bat0-trunk.conf ${D}${systemd_unitdir}/network/50-bat0.network.d/60-trunk.conf
}

FILES:${PN} += "${systemd_unitdir}/network/"
