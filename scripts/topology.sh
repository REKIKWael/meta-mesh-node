#!/bin/bash
# Lance la topologie en losange, chaque nœud dans une fenêtre tmux :
#   A=1, B=2, C=3, D=4 ; liens A-B, B-C, A-D, D-C (A et C sans lien direct).
#   E=5 rejoint le maillage en marche : liens C-E et D-E.
# Usage : ./scripts/topology.sh          lance A, B, C, D ; puis : tmux attach -t mesh
#         ./scripts/topology.sh add 5    ajoute le nœud 5 au maillage en marche
#         ./scripts/topology.sh stop     arrête tous les nœuds
# Variables transmises aux nœuds : KVM, IMAGE (voir run-node.sh)
set -e

SESSION=mesh
SCRIPTS=$(cd "$(dirname "$0")" && pwd)

# Voisins de chaque nœud. Les liens vers 5 existent dès le départ chez 3 et 4 :
# tant que 5 est éteint, ce qu'ils y envoient se perd, comme un câble branché dans le vide.
declare -A PEERS=( [1]="2 4" [2]="1 3" [3]="2 4 5" [4]="1 3 5" [5]="3 4" )
# Nœuds lancés au démarrage (les autres arrivent avec « add »)
FIRST_NODES="1 2 3 4"

# Lance un nœud dans sa propre fenêtre tmux (crée la session au premier nœud)
start_node() {
    local ID=$1
    # Après l'arrêt du nœud, la fenêtre reste ouverte pour lire les messages
    local CMD="KVM=${KVM:-0} IMAGE=${IMAGE:-mesh-node-image-dev} $SCRIPTS/run-node.sh $ID ${PEERS[$ID]}"
    CMD+="; echo; echo 'Nœud $ID arrêté. Entrée pour fermer la fenêtre.'; read r"
    if tmux has-session -t "$SESSION" 2> /dev/null; then
        tmux new-window -t "$SESSION" -n "node-$ID" "$CMD"
    else
        tmux new-session -d -s "$SESSION" -n "node-$ID" "$CMD"
    fi
    echo "node-$ID : voisins ${PEERS[$ID]}, SSH sur le port $((2200 + ID)), état sur le port $((2300 + ID))"
}

command -v tmux > /dev/null || { echo "tmux absent : sudo apt install tmux" >&2; exit 1; }

case "${1:-}" in
stop)
    # Arrêt brutal sans risque : en mode snapshot, rien n'est écrit sur l'image
    tmux kill-session -t "$SESSION" && echo "Nœuds arrêtés."
    exit 0 ;;
add)
    ID=${2:-}
    if [ -z "$ID" ] || [ -z "${PEERS[$ID]:-}" ]; then
        echo "Usage : $0 add <id>, avec un id qui a des voisins dans PEERS" >&2; exit 1
    fi
    if ! tmux has-session -t "$SESSION" 2> /dev/null; then
        echo "Pas de session $SESSION : lance d'abord ./scripts/topology.sh" >&2; exit 1
    fi
    if tmux list-windows -t "$SESSION" -F '#W' | grep -qx "node-$ID"; then
        echo "La fenêtre node-$ID existe déjà" >&2; exit 1
    fi
    start_node "$ID"
    exit 0 ;;
esac

if tmux has-session -t "$SESSION" 2> /dev/null; then
    echo "La session $SESSION existe déjà : ./scripts/topology.sh stop" >&2
    exit 1
fi

for ID in $FIRST_NODES; do
    start_node "$ID"
done

echo "Session tmux \"$SESSION\" lancée : tmux attach -t $SESSION"
