#!/bin/sh
# Identité du nœud, déduite de la MAC d'une carte de maillage.
# Les cartes de maillage ont une MAC 02:00:00:00:<id>:<voisin> (en hexadécimal) :
# le 5e octet donne l'identifiant du nœud.
# Résultat : nom d'hôte node-<id> et fichier /run/node-identity/env.
set -eu

for f in /sys/class/net/*/address; do
    mac=$(cat "$f")
    case "$mac" in
        02:00:00:00:*)
            id=$((0x$(echo "$mac" | cut -d: -f5)))
            name="node-$id"
            hostname "$name"
            mkdir -p /run/node-identity
            printf 'NODE_ID=%s\nNODE_NAME=%s\n' "$id" "$name" > /run/node-identity/env
            echo "Identité : $name (carte $(basename "$(dirname "$f")"), MAC $mac)"
            exit 0
            ;;
    esac
done

echo "Aucune carte de maillage (MAC 02:00:00:00:...) : identité inconnue" >&2
exit 1
