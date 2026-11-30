# Avahi limité au maillage, et annonce du service meshd
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
SRC_URI += "file://meshd.service"

do_install:append() {
    # N'écouter et n'annoncer que sur bat0 (jamais sur l'interface d'administration)
    sed -i -e 's/^#allow-interfaces=.*/allow-interfaces=bat0/' ${D}${sysconfdir}/avahi/avahi-daemon.conf
    grep -q '^allow-interfaces=bat0$' ${D}${sysconfdir}/avahi/avahi-daemon.conf || \
        bbfatal "allow-interfaces introuvable dans avahi-daemon.conf"

    install -m 0644 ${UNPACKDIR}/meshd.service ${D}${sysconfdir}/avahi/services/
}
