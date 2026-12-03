#!/bin/bash
# Lance un nœud de maillage sous QEMU, avec un lien point à point par voisin.
# Usage : ./scripts/run-node.sh <id> <voisin> [<voisin>...]
#   Exemple : ./scripts/run-node.sh 1 2 4   (nœud 1, relié aux nœuds 2 et 4)
# Variables d'environnement :
#   KVM=1      : accélération matérielle (/dev/kvm)
#   IMAGE=...  : image à lancer (par défaut : mesh-node-image-dev)
#   WORK_DIR=. : dossier de build (par défaut : ~/yocto-mesh)
set -e

usage() { echo "Usage : $0 <id> <voisin> [<voisin>...]   (identifiants de 1 à 99)" >&2; exit 1; }
valid_id() { [[ $1 =~ ^[1-9][0-9]?$ ]]; }   # 1 à 99, sans zéro devant

[ $# -ge 2 ] || usage
ID=$1; shift
valid_id "$ID" || usage

WORK_DIR=${WORK_DIR:-$HOME/yocto-mesh}
IMAGE=${IMAGE:-mesh-node-image-dev}

# 1. Un lien UDP par voisin. Port local : 10000 + 100 x (moi) + (voisin),
#    port distant : l'inverse. MAC : 02:00:00:00:<moi>:<voisin> (en hexadécimal).
LINKS=""
for PEER in "$@"; do
    valid_id "$PEER" && [ "$PEER" != "$ID" ] || usage
    LPORT=$((10000 + 100 * ID + PEER))
    RPORT=$((10000 + 100 * PEER + ID))
    MAC=$(printf '02:00:00:00:%02x:%02x' "$ID" "$PEER")
    LINKS+=" -netdev dgram,id=l$PEER,local.type=inet,local.host=127.0.0.1,local.port=$LPORT"
    LINKS+=",remote.type=inet,remote.host=127.0.0.1,remote.port=$RPORT"
    LINKS+=" -device e1000,netdev=l$PEER,mac=$MAC"
done

# 2. Administration, ports du PC redirigés vers le nœud (lu par runqemu) :
#    SSH sur le port 2200 + id, état du nœud (mesh-status) sur le port 2300 + id
export QB_SLIRP_OPT="-netdev user,id=net0,hostfwd=tcp:127.0.0.1:$((2200 + ID))-:22,hostfwd=tcp:127.0.0.1:$((2300 + ID))-:4243"

# 3. Image décompressée une seule fois, sous un nom temporaire puis renommée :
#    plusieurs nœuds lancés en même temps ne lisent jamais un fichier à moitié écrit.
DEPLOY="$WORK_DIR/build/tmp/deploy/images/qemux86-64"
ZST=$(readlink -f "$DEPLOY/$IMAGE-qemux86-64.rootfs.ext4.zst")
[ -f "$ZST" ] || { echo "Image introuvable : $DEPLOY/$IMAGE-qemux86-64.rootfs.ext4.zst" >&2; exit 1; }
if [ ! -f "${ZST%.zst}" ]; then
    zstd -d -q "$ZST" -o "${ZST%.zst}.$$"
    mv "${ZST%.zst}.$$" "${ZST%.zst}"
fi

# 4. Environnement Yocto, puis QEMU
cd "$WORK_DIR"
source layers/openembedded-core/oe-init-build-env build > /dev/null
OPTS="nographic slirp snapshot"
if [ "${KVM:-0}" = "1" ]; then
    [ -w /dev/kvm ] || { echo "/dev/kvm inaccessible : sudo usermod -aG kvm \$USER, puis wsl --shutdown" >&2; exit 1; }
    OPTS+=" kvm"
fi
echo "Nœud $ID : voisins $*, SSH sur le port $((2200 + ID)), état sur le port $((2300 + ID))"
exec runqemu qemux86-64 "$IMAGE" $OPTS qemuparams="$LINKS"
