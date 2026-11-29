#!/bin/bash
# Lance la topologie en losange, chaque nœud dans une fenêtre tmux :
#   A=1, B=2, C=3, D=4 ; liens A-B, B-C, A-D, D-C (A et C sans lien direct).
# Usage : ./scripts/topology.sh        puis : tmux attach -t mesh
#         ./scripts/topology.sh stop   arrête tous les nœuds
# Variables transmises aux nœuds : KVM, IMAGE (voir run-node.sh)
set -e

SESSION=mesh
SCRIPTS=$(cd "$(dirname "$0")" && pwd)

# Voisins de chaque nœud
declare -A PEERS=( [1]="2 4" [2]="1 3" [3]="2 4" [4]="1 3" )

command -v tmux > /dev/null || { echo "tmux absent : sudo apt install tmux" >&2; exit 1; }

if [ "${1:-}" = "stop" ]; then
    # Arrêt brutal sans risque : en mode snapshot, rien n'est écrit sur l'image
    tmux kill-session -t "$SESSION" && echo "Nœuds arrêtés."
    exit 0
fi

if tmux has-session -t "$SESSION" 2> /dev/null; then
    echo "La session $SESSION existe déjà : ./scripts/topology.sh stop" >&2
    exit 1
fi

for ID in 1 2 3 4; do
    # Après l'arrêt du nœud, la fenêtre reste ouverte pour lire les messages
    CMD="KVM=${KVM:-0} IMAGE=${IMAGE:-mesh-node-image-dev} $SCRIPTS/run-node.sh $ID ${PEERS[$ID]}"
    CMD+="; echo; echo 'Nœud $ID arrêté. Entrée pour fermer la fenêtre.'; read r"
    if [ "$ID" = 1 ]; then
        tmux new-session -d -s "$SESSION" -n "node-$ID" "$CMD"
    else
        tmux new-window -t "$SESSION" -n "node-$ID" "$CMD"
    fi
    echo "node-$ID : voisins ${PEERS[$ID]}, SSH sur le port $((2200 + ID))"
done

echo "Session tmux \"$SESSION\" lancée : tmux attach -t $SESSION"
