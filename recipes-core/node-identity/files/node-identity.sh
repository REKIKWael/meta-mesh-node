#!/bin/sh
# Identité du nœud, déduite de la MAC d'une carte de maillage.
# Les cartes de maillage ont une MAC 02:00:00:00:<id>:<voisin> (en hexadécimal) :
# le 5e octet donne l'identifiant du nœud.
# Résultat : nom d'hôte node-<id>, fichier /run/node-identity/env,
# et adresses de bat0 en double pile, lues ensuite par systemd-networkd.
set -eu

# Préfixe IPv6 ULA du maillage (RFC 4193 : fd + 40 bits tirés au hasard une fois)
ULA_PREFIX="fd25:803c:29e7"
NETDIR=/run/systemd/network

for f in /sys/class/net/*/address; do
    mac=$(cat "$f")
    case "$mac" in
        02:00:00:00:*)
            hex=$(echo "$mac" | cut -d: -f5)
            id=$((0x$hex))
            name="node-$id"
            hostname "$name"
            mkdir -p /run/node-identity
            printf 'NODE_ID=%s\nNODE_NAME=%s\n' "$id" "$name" > /run/node-identity/env

            # bat0 : MAC fixe (adresse lien-local prévisible) et adresses du nœud
            mkdir -p "$NETDIR/50-bat0.netdev.d" "$NETDIR/50-bat0.network.d"
            printf '[NetDev]\nMACAddress=02:00:00:00:%s:00\n' "$hex" > "$NETDIR/50-bat0.netdev.d/identity.conf"
            cat > "$NETDIR/50-bat0.network.d/identity.conf" << EOF
[Address]
Address=10.99.0.$id/24
DuplicateAddressDetection=ipv4

[Address]
Address=$ULA_PREFIX::$id/64
EOF
            echo "Identité : $name (carte $(basename "$(dirname "$f")"), MAC $mac)"
            echo "bat0 : 10.99.0.$id/24 et $ULA_PREFIX::$id/64"
            exit 0
            ;;
    esac
done

echo "Aucune carte de maillage (MAC 02:00:00:00:...) : identité inconnue" >&2
exit 1
