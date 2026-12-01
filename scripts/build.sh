#!/bin/bash
# Construit les images Yocto du nœud de maillage (meta-mesh-node).
# Yocto 6.0 "wrynose" (LTS), cible qemux86-64, dépôts figés sur un commit précis.
# Usage : ./scripts/build.sh [dossier_de_travail]   (par défaut : ~/yocto-mesh)
# Options (variables d'environnement) :
#   SSTATE_MIRROR=1 : réutilise les résultats déjà compilés par le
#     Yocto Project (cache sstate en ligne), build beaucoup plus court
#   DRY_RUN=1 : vérifie la configuration et calcule toutes les tâches
#     (bitbake -n), sans rien compiler
# Le script peut être relancé : il ne refait que ce qui manque.
set -e

# Commits figés : haut des branches LTS au 20 novembre 2026
# (release yocto-6.0.4 + correctifs, dont sécurité). Un tag peut être
# déplacé, un SHA non : on fige donc par SHA.
BITBAKE_BRANCH=2.18     # version de BitBake associée à wrynose
YOCTO_BRANCH=wrynose    # branche LTS d'OpenEmbedded-Core et des couches
BITBAKE_REV=6e260eb6ab1631607ea414d9ff8ede1155faa5d9    # branche 2.18 au 07/10/2026
OECORE_REV=16a03ed6c2db2fa1d7edac4f288a74958a00eb9f     # branche wrynose au 20/11/2026
META_YOCTO_REV=e941c69844c28fc40c4f149251f7281207525abe # branche wrynose au 20/11/2026
META_OE_REV=c0fcd7cca3760ef24e087ac4a31b8f357cb204da    # branche wrynose au 09/11/2026
# Qt 6.12 LTS (étape 4) : la couche meta-qt6 suit les versions de Qt.
# Branche de la release 6.12.1, testée par Qt avec wrynose.
META_QT6_BRANCH=6.12.1
META_QT6_REV=62cf7e0ea679f5c3b8afea1f311e66569216b605   # tag v6.12.1 du 18/11/2026

IMAGES="mesh-node-image mesh-node-image-dev"
LAYER_DIR=$(cd "$(dirname "$0")/.." && pwd)
WORK_DIR=${1:-$HOME/yocto-mesh}

# BitBake refuse de démarrer sans la locale en_US.UTF-8
if ! locale -a | grep -qi '^en_US\.utf-\?8$'; then
    echo "Locale en_US.UTF-8 absente : sudo locale-gen en_US.UTF-8" >&2
    exit 1
fi

# 1. Sources : BitBake et les couches, chacune dans son dépôt, au commit figé
mkdir -p "$WORK_DIR/layers"
cd "$WORK_DIR/layers"

get_repo() {   # get_repo <url> <dossier> <branche> <commit>
    [ -d "$2" ] || git clone -b "$3" "$1" "$2"
    # Commit absent (SHA changé dans ce script) : on met la branche à jour
    git -C "$2" cat-file -e "$4^{commit}" 2>/dev/null || git -C "$2" fetch origin "$3"
    git -C "$2" checkout -q "$4"
    echo "$2 : $(git -C "$2" log -1 --format='%h du %cd' --date=short)"
}
get_repo https://git.openembedded.org/bitbake           bitbake           "$BITBAKE_BRANCH" "$BITBAKE_REV"
get_repo https://git.openembedded.org/openembedded-core openembedded-core "$YOCTO_BRANCH"   "$OECORE_REV"
get_repo https://git.yoctoproject.org/meta-yocto        meta-yocto        "$YOCTO_BRANCH"   "$META_YOCTO_REV"
get_repo https://git.openembedded.org/meta-openembedded meta-openembedded "$YOCTO_BRANCH"   "$META_OE_REV"
get_repo https://code.qt.io/yocto/meta-qt6.git          meta-qt6          "$META_QT6_BRANCH" "$META_QT6_REV"

# 2. Environnement de build : PATH, variables, et dossier build/
cd "$WORK_DIR"
source layers/openembedded-core/oe-init-build-env build > /dev/null

# 3. Couches : distribution Poky, meta-oe, meta-python (exigée par
#    meta-networking et meta-qt6), meta-networking, meta-qt6, puis cette couche
bitbake-layers add-layer \
    "$WORK_DIR/layers/meta-yocto/meta-poky" \
    "$WORK_DIR/layers/meta-openembedded/meta-oe" \
    "$WORK_DIR/layers/meta-openembedded/meta-python" \
    "$WORK_DIR/layers/meta-openembedded/meta-networking" \
    "$WORK_DIR/layers/meta-qt6" \
    "$LAYER_DIR"

# 4. Configuration locale, ajoutée une seule fois.
#    Aucune option de développement ici : elles sont dans mesh-node-image-dev.
if ! grep -q "meta-mesh-node" conf/local.conf; then
    cat >> conf/local.conf << 'EOF'

# --- meta-mesh-node ---
DISTRO = "poky"
MACHINE = "qemux86-64"
# systemd au lieu de SysVinit (Poky garde SysVinit par défaut en 6.0)
INIT_MANAGER = "systemd"
# Supprime les fichiers de travail après chaque recette : beaucoup moins de disque
INHERIT += "rm_work"
EOF
fi

# Sources de Qt par https : le protocole git:// (port 9418), choisi par défaut
# dans meta-qt6, est souvent bloqué par les pare-feu
if ! grep -q "QT_GIT_PROTOCOL" conf/local.conf; then
    cat >> conf/local.conf << 'EOF'
# Sources de Qt (meta-qt6) par https plutôt que git://
QT_GIT_PROTOCOL = "https"
EOF
fi

if [ "${SSTATE_MIRROR:-0}" = "1" ] && ! grep -q "sstate.yoctoproject.org" conf/local.conf; then
    cat >> conf/local.conf << 'EOF'
# Cache sstate en ligne du Yocto Project
BB_HASHSERVE_UPSTREAM = "wss://hashserv.yoctoproject.org/ws"
SSTATE_MIRRORS ?= "file://.* http://sstate.yoctoproject.org/all/PATH;downloadfilename=PATH"
EOF
fi

# 5. Build des deux images (ou simple vérification avec DRY_RUN=1)
if [ "${DRY_RUN:-0}" = "1" ]; then
    bitbake -n $IMAGES
    echo "Vérification terminée : rien n'a été compilé."
    exit 0
fi
bitbake $IMAGES

echo "Images : $WORK_DIR/build/tmp/deploy/images/qemux86-64/"
