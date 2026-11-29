SUMMARY = "Node identity: hostname and node id derived from the mesh MAC address"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = " \
    file://node-identity.sh \
    file://node-identity.service \
"
S = "${UNPACKDIR}"

inherit allarch systemd

SYSTEMD_SERVICE:${PN} = "node-identity.service"

do_install() {
    install -D -m 0755 ${S}/node-identity.sh ${D}${sbindir}/node-identity
    install -D -m 0644 ${S}/node-identity.service ${D}${systemd_system_unitdir}/node-identity.service
    sed -i -e 's,@SBINDIR@,${sbindir},g' ${D}${systemd_system_unitdir}/node-identity.service
}
