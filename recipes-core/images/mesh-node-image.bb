SUMMARY = "Mesh node image: minimal system without development options"
LICENSE = "MIT"

# Même base que core-image-minimal (OpenEmbedded-Core).
# Les étapes suivantes ajoutent le maillage, la découverte et meshd.
IMAGE_INSTALL = " \
    packagegroup-core-boot \
    ${CORE_IMAGE_EXTRA_INSTALL} \
"

IMAGE_LINGUAS = " "

inherit core-image

IMAGE_ROOTFS_SIZE ?= "8192"
IMAGE_ROOTFS_EXTRA_SPACE:append = "${@bb.utils.contains("DISTRO_FEATURES", "systemd", " + 4096", "", d)}"
