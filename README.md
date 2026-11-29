# meta-mesh-node

Couche Yocto pour un **réseau maillé de nœuds mobiles**, sans serveur central : des nœuds Linux embarqués qui se découvrent, se relaient et accueillent un nouveau nœud tout seuls.

Projet personnel (novembre 2026). Yocto Project **6.0 « Wrynose » (LTS)**, cible **qemux86-64**, distribution de référence **Poky** avec **systemd**. Tout tourne sous QEMU, sur un seul PC.

Le démon `meshd` (étape 4) reprendra la logique d'`iotd` ([meta-iot-gateway](https://github.com/REKIKWael/meta-iot-gateway)), réécrite en C++ avec Qt.

## État du projet

| Étape | Contenu | État |
| --- | --- | --- |
| 0 | Couche, image principale et variante de développement, build reproductible | Terminée (29/11/2026) |
| 1 | Plusieurs nœuds QEMU reliés en losange | Terminée (29/11/2026) |
| 2 | Maillage BATMAN-adv | Prévue |
| 3 | Adressage et découverte sans serveur (mDNS) | Prévue |
| 4 | Démon meshd en C++ / Qt, échanges pair à pair | Prévue |
| 5 | Switch logiciel, VLAN et routage | Prévue |
| 6 | Sécurité : MACsec, HMAC, image durcie | Prévue |
| 7 | Scénarios de test automatisés et mesures | Prévue |
| 8 | Écran de supervision Qt Quick | Prévue |

## Contenu

```
meta-mesh-node/
├── conf/layer.conf                  # dépend de core, meta-oe, meta-networking
├── recipes-core/images/
│   ├── mesh-node-image.bb           # image principale, sans options de développement
│   └── mesh-node-image-dev.bb       # même image + root sans mot de passe + SSH (dropbear) + iproute2
├── recipes-core/node-identity/      # nom d'hôte et identifiant déduits de la MAC de maillage
└── scripts/
    ├── build.sh                     # sources figées, configuration et build
    ├── run-node.sh                  # lance un nœud QEMU et ses liens
    └── topology.sh                  # lance les quatre nœuds en losange dans tmux
```

- **`mesh-node-image`** : système minimal (base de `core-image-minimal`), compte root verrouillé, pas de serveur SSH. La recette **refuse** les options qui ouvrent l'accès root (`empty-root-password`, `allow-empty-password`, `allow-root-login`, `serial-autologin-root`), même si elles arrivent par `EXTRA_IMAGE_FEATURES` dans `local.conf` : l'image est alors ignorée, avec un message clair.
- **`mesh-node-image-dev`** : reprend l'image principale avec `require` et ajoute root sans mot de passe et dropbear. Pour le développement et les tests uniquement.

## Versions figées

`build.sh` place chaque dépôt sur un commit précis (SHA), pour un build reproductible :

| Dépôt | Branche | Commit | Date |
| --- | --- | --- | --- |
| bitbake | 2.18 | `6e260eb6ab16` | 07/10/2026 |
| openembedded-core | wrynose | `16a03ed6c2db` | 20/11/2026 |
| meta-yocto | wrynose | `e941c69844c2` | 20/11/2026 |
| meta-openembedded | wrynose | `c0fcd7cca376` | 09/11/2026 |

C'est l'état des branches LTS au 20 novembre 2026 : la release `yocto-6.0.4` plus les correctifs publiés depuis. Le système s'annonce en version 6.0.5, qui n'est pas encore publiée. Pour monter de version : changer les SHA dans `build.sh`, puis relancer le build et les tests.

## Construire

Prérequis : Ubuntu 24.04 (testé sous WSL2), les paquets hôtes de la documentation Yocto (« Required Packages for the Build Host ») et la locale `en_US.UTF-8`.

```bash
git clone https://github.com/REKIKWael/meta-mesh-node.git
cd meta-mesh-node
DRY_RUN=1 SSTATE_MIRROR=1 ./scripts/build.sh    # vérification, rien n'est compilé
SSTATE_MIRROR=1 ./scripts/build.sh              # build des deux images
```

- Dossier de travail par défaut : `~/yocto-mesh` (un autre peut être passé en argument).
- `SSTATE_MIRROR=1` : réutilise le cache sstate en ligne du Yocto Project.
- `DRY_RUN=1` : `bitbake -n`, calcule toutes les tâches sans les exécuter.

## Lancer

```bash
cd ~/yocto-mesh
source layers/openembedded-core/oe-init-build-env build
runqemu qemux86-64 mesh-node-image-dev nographic slirp snapshot
```

Connexion `root` sans mot de passe sur la console, ou en SSH depuis le PC :

```bash
ssh -p 2222 -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null root@127.0.0.1
```

`snapshot` est obligatoire avec les images `.ext4.zst`. Les changements étant jetés à l'arrêt, la clé SSH de la machine change à chaque démarrage, d'où les options `-o` (acceptables uniquement pour une machine de test locale). Pour quitter : `poweroff`, ou `Ctrl+A` puis `X`.

## Tests de l'étape 0 (29/11/2026)

| Test | Action | Résultat |
| --- | --- | --- |
| Dépendances de la couche | Ajout sans meta-oe ni meta-networking | Refusé : `depends on layer 'networking-layer'` |
| Refus des options de développement | `EXTRA_IMAGE_FEATURES` avec `empty-root-password` | `mesh-node-image was skipped: options de développement interdites…` ; la variante -dev reste constructible |
| Simulation du build | `DRY_RUN=1 SSTATE_MIRROR=1 ./scripts/build.sh` | 5 732 tâches ; sstate : 2 893 objets, 99 % réutilisés, 21 à compiler |
| Build | `SSTATE_MIRROR=1 ./scripts/build.sh` | Les deux images construites |
| Contenu de l'image principale | `/etc/shadow`, manifest | `root:*` (verrouillé), pas de dropbear |
| Contenu de la variante -dev | `/etc/shadow`, `/etc/default/dropbear` | `root:` (vide), `DROPBEAR_EXTRA_ARGS=" -B"` |
| Démarrage de l'image principale | Connexion root | `Login incorrect` |
| Démarrage de la variante -dev | Connexion root, `systemctl is-system-running` | `running` ; `dropbear.socket` actif ; Poky 6.0.5 (wrynose) |
| SSH | `ssh -p 2222 root@127.0.0.1 'uname -r'` | `6.18.59-yocto-standard` |

## Banc de test : quatre nœuds en losange

```
         node-2 (B)
        /          \
node-1 (A)        node-3 (C)
        \          /
         node-4 (D)
```

- Chaque nœud est une machine QEMU démarrée depuis la même image, en mode `snapshot`.
- Chaque trait est un lien Ethernet point à point : un tunnel UDP sur `127.0.0.1` (`-netdev dgram`). Il n'y a pas de connexion à maintenir, donc un nœud peut s'arrêter et redémarrer dans n'importe quel ordre.
- Une carte de maillage `e1000` par voisin, de MAC `02:00:00:00:<id>:<voisin>`, et une carte d'administration `virtio` (slirp), avec SSH sur le port `2200 + id` du PC.
- Au démarrage, le service `node-identity` lit la MAC de maillage et en déduit le nom `node-<id>` et le fichier `/run/node-identity/env`.

```bash
./scripts/topology.sh          # lance les 4 nœuds dans la session tmux "mesh"
tmux attach -t mesh            # Ctrl+B puis 0 à 3 pour changer de nœud, Ctrl+B d pour sortir
./scripts/topology.sh stop     # arrête tout
./scripts/run-node.sh 1 2 4    # ou un seul nœud : id 1, voisins 2 et 4
```

## Tests de l'étape 1 (29/11/2026)

| Test | Action | Résultat |
| --- | --- | --- |
| Noms | `ssh -p 220N root@127.0.0.1 hostname`, pour N de 1 à 4 | `node-1` à `node-4` |
| Identité | `journalctl -u node-identity` sur node-1 | `Identité : node-1 (carte eth1, MAC 02:00:00:00:01:02)` |
| Voisins directs | ping lien-local de node-1 vers B et vers D | 3/3 réponses (4 à 12 ms) |
| Pas de lien A–C | ping lien-local de node-1 vers C, par B et par D | 0/3 (100 % de pertes) : il faut un relais, c'est l'objet de l'étape 2 |

## Limites

- Tout est simulé sous QEMU, sur un seul PC : pas de radio ni de matériel réel pour l'instant.
- Poky est une distribution de référence, pas de production : un produit aurait sa propre distribution.
- L'image principale n'a encore aucun compte utilisable : le durcissement complet (utilisateur dédié, pare-feu, services retirés) arrive à l'étape 6.
- Testé uniquement sous Ubuntu 24.04 / WSL2.
- Pas de KVM sur ce PC (virtualisation imbriquée indisponible sous WSL2) : les nœuds sont émulés et démarrent en 1 à 2 minutes.
- Les liens sont des tunnels UDP locaux, sans pertes ni latence réalistes (elles seront simulées avec netem à l'étape 7).
- Une image démarrée sans carte de maillage n'a pas d'identité : `node-identity` échoue volontairement, ce qui se voit dans `systemctl --failed`.

## Licence

MIT, voir [LICENSE](LICENSE).
