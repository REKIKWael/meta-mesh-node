SUMMARY = "B.A.T.M.A.N. advanced control and management tool"
HOMEPAGE = "https://www.open-mesh.org/"
SECTION = "net"

# Version alignée sur BATMAN-adv du noyau 6.18 (/sys/module/batman_adv/version)
LICENSE = "GPL-2.0-only & MIT & ISC"
LIC_FILES_CHKSUM = " \
    file://LICENSES/preferred/GPL-2.0;md5=fc6177742f3ff0569ececd42b9b7d5fc \
    file://LICENSES/preferred/MIT;md5=e8f57dd048e186199433be2c41bd3d6d \
    file://LICENSES/deprecated/ISC;md5=d64caa11eb12d84154b6bbaf5ed1273e \
"

SRC_URI = "https://downloads.open-mesh.org/batman/releases/batman-adv-${PV}/${BP}.tar.gz"
SRC_URI[sha256sum] = "566aa4fd74355e8d5dd2bd21c25e98cc068e77fd08e19f80b8e2b5edde7c8e65"

DEPENDS = "libnl"

inherit pkgconfig

EXTRA_OEMAKE = "PREFIX=${prefix} SBINDIR=${sbindir} MANDIR=${mandir}"

do_install() {
    oe_runmake install DESTDIR=${D}
}
