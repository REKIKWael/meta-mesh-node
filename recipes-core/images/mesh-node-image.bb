SUMMARY = "Mesh node image: minimal system without development options"
LICENSE = "MIT"

# Même base que core-image-minimal (OpenEmbedded-Core).
# Les étapes suivantes ajoutent le maillage, la découverte et meshd.
IMAGE_INSTALL = " \
    packagegroup-core-boot \
    node-identity \
    ${CORE_IMAGE_EXTRA_INSTALL} \
"

IMAGE_LINGUAS = " "

inherit core-image

IMAGE_ROOTFS_SIZE ?= "8192"
IMAGE_ROOTFS_EXTRA_SPACE:append = "${@bb.utils.contains("DISTRO_FEATURES", "systemd", " + 4096", "", d)}"

# Options qui ouvrent l'accès root : refusées dans cette image, même si
# local.conf les ajoute par EXTRA_IMAGE_FEATURES. La variante -dev vide la liste.
MESH_FORBIDDEN_FEATURES = "empty-root-password allow-empty-password allow-root-login serial-autologin-root"

python () {
    forbidden = set(d.getVar('MESH_FORBIDDEN_FEATURES').split())
    found = forbidden & set(d.getVar('IMAGE_FEATURES').split())
    if found:
        raise bb.parse.SkipRecipe("options de développement interdites dans l'image principale : %s "
                                  "(elles vont dans mesh-node-image-dev)" % " ".join(sorted(found)))
}
#Outils réseau complets pour le diagnostic (ip -br, ip -d link...)
IMAGE_INSTALL += "iproute2"
