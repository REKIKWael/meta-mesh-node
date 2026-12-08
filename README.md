# meta-mesh-node

Couche Yocto pour un **réseau maillé de nœuds mobiles**, sans serveur central : des nœuds Linux embarqués qui se découvrent, se relaient et accueillent un nouveau nœud tout seuls.

Projet personnel (novembre-décembre 2026). Yocto Project **6.0 « Wrynose » (LTS)**, cible **qemux86-64**, distribution de référence **Poky** avec **systemd**. Tout tourne sous QEMU, sur un seul PC.

Le démon `meshd` reprend la logique d'`iotd` ([meta-iot-gateway](https://github.com/REKIKWael/meta-iot-gateway)), réécrite en C++ avec Qt.

![Écran de supervision meshview : les quatre nœuds du banc de test, dessinés comme leurs switchs, avec leurs équipements, leurs adresses IPv6 et leur trafic](docs/meshview-synoptique.png)

*L'écran de supervision (étape 6), sur les quatre nœuds émulés, pendant des flux vidéo et de commande : chaque nœud est dessiné comme son switch, entouré de ses équipements, avec leurs adresses IPv6 et leur trafic. Les liens du maillage portent leur qualité (tq) dans chaque sens.*

## État du projet

| Étape | Contenu | État |
| --- | --- | --- |
| 0 | Couche, image principale et variante de développement, build reproductible | Terminée (29/11/2026) |
| 1 | Plusieurs nœuds QEMU reliés en losange | Terminée (29/11/2026) |
| 2 | Maillage BATMAN-adv | Terminée (30/11/2026) |
| 3 | Adressage et découverte sans serveur (mDNS) | Terminée (01/12/2026) |
| 4 | Démon meshd en C++ / Qt, échanges pair à pair | Terminée (02/12/2026) |
| 5 | Switch logiciel : VLAN, trunk par le maillage, multicast, qualité de service | Terminée (03/12/2026) |
| 6 | Écran de supervision Qt Quick, sur le PC | Terminée (08/12/2026) |
| 7 | Sécurité : MACsec, HMAC, image durcie | Prévue |
| 8 | Scénarios de test automatisés et mesures | Prévue |

## Contenu

```
meta-mesh-node/
├── conf/layer.conf                  # dépend de core, meta-oe, meta-networking, meta-qt6
├── recipes-core/images/
│   ├── mesh-node-image.bb           # image principale, sans options de développement
│   └── mesh-node-image-dev.bb       # même image + root sans mot de passe + SSH (dropbear) + outils de test + équipements simulés
├── recipes-core/node-identity/      # nom d'hôte, identifiant et adresses de bat0 déduits de la MAC de maillage
├── recipes-connectivity/avahi/      # avahi limité à bat0 et annonce du service _meshd._udp
├── recipes-kernel/linux/            # feature mesh : BATMAN-adv, bridge/VLAN, IGMP snooping, QoS, nftables, MACsec, netem
├── recipes-mesh/meshd/              # démon meshd (C++20, Qt 6), service systemd isolé, tests Qt Test
├── recipes-mesh/mesh-status/        # mesh-statusd : état du nœud pour l'écran de supervision (port 4243, carte d'administration)
├── recipes-networking/
│   ├── batctl/                      # outil d'administration de BATMAN-adv (2025.4)
│   ├── mesh-lan-sim/                # équipements simulés sur le switch (image de dev) : sources vidéo, calculateur, postes, inventaire
│   ├── mesh-network-config/         # bat0 et cartes de maillage configurées par systemd-networkd
│   └── mesh-switch-config/          # switch br0 : VLAN, profils de port, trunk par le maillage, IGMP snooping, QoS
├── recipes-qt/qtbase/               # Qt sans interface graphique, journaux vers journald
├── scripts/
│   ├── build.sh                     # sources figées, configuration et build
│   ├── run-node.sh                  # lance un nœud QEMU et ses liens
│   └── topology.sh                  # lance les quatre nœuds en losange dans tmux, ajoute le nœud 5 en marche
├── tools/meshview/                  # écran de supervision sur le PC (C++20, Qt Quick), tests Qt Test, rejeu sans QEMU
└── docs/                            # capture de l'écran
```

- **`mesh-node-image`** : système minimal (base de `core-image-minimal`) avec avahi, la résolution des noms `.local`, le démon `meshd`, le switch logiciel et `mesh-statusd`, compte root verrouillé, pas de serveur SSH. La recette **refuse** les options qui ouvrent l'accès root (`empty-root-password`, `allow-empty-password`, `allow-root-login`, `serial-autologin-root`), même si elles arrivent par `EXTRA_IMAGE_FEATURES` dans `local.conf` : l'image est alors ignorée, avec un message clair.
- **`mesh-node-image-dev`** : reprend l'image principale avec `require` et ajoute root sans mot de passe, dropbear, les outils de test (`iproute2` complet, `batctl`, `avahi-utils`, `iperf2`, `tcpdump`) et les équipements simulés de l'étape 5. Pour le développement et les tests uniquement.
- Les deux images écartent `busybox-syslog` (`BAD_RECOMMENDATIONS`) : journald reçoit déjà tous les journaux, noyau compris (voir l'étape 3).

## Versions figées

`build.sh` place chaque dépôt sur un commit précis (SHA), pour un build reproductible :

| Dépôt | Branche | Commit | Date |
| --- | --- | --- | --- |
| bitbake | 2.18 | `6e260eb6ab16` | 07/10/2026 |
| openembedded-core | wrynose | `16a03ed6c2db` | 20/11/2026 |
| meta-yocto | wrynose | `e941c69844c2` | 20/11/2026 |
| meta-openembedded | wrynose | `c0fcd7cca376` | 09/11/2026 |
| meta-qt6 | 6.12.1 | `62cf7e0ea679` | 18/11/2026 |

C'est l'état des branches LTS au 20 novembre 2026 : la release `yocto-6.0.4` plus les correctifs publiés depuis. Le système s'annonce en version 6.0.5, qui n'est pas encore publiée. meta-qt6 est sur le tag `v6.12.1` (Qt 6.12 LTS), testé par Qt avec wrynose. Pour monter de version : changer les SHA dans `build.sh`, puis relancer le build et les tests.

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
- Les sources de Qt sont téléchargées en https (`QT_GIT_PROTOCOL`) : le protocole `git://` choisi par défaut dans meta-qt6 est souvent bloqué par les pare-feu.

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
        \          /     |
         node-4 (D)      |
                \        |
                 node-5 (E)      ajouté pendant que les autres tournent
```

- Chaque nœud est une machine QEMU démarrée depuis la même image, en mode `snapshot`.
- Chaque trait est un lien Ethernet point à point : un tunnel UDP sur `127.0.0.1` (`-netdev dgram`). Il n'y a pas de connexion à maintenir, donc un nœud peut s'arrêter et redémarrer dans n'importe quel ordre.
- Une carte de maillage `e1000` par voisin, de MAC `02:00:00:00:<id>:<voisin>`, et une carte d'administration `virtio` (slirp), avec SSH sur le port `2200 + id` du PC et l'état du nœud pour l'écran de supervision (étape 6) sur le port `2300 + id`.
- Au démarrage, le service `node-identity` lit la MAC de maillage et en déduit le nom `node-<id>`, le fichier `/run/node-identity/env` et les adresses de `bat0` (étape 3).
- E (`node-5`) n'est pas lancé au départ. Ses liens avec C et D existent dès le démarrage de C et D : tant que E est éteint, ce qu'ils y envoient se perd, comme sur un câble branché dans le vide.

```bash
./scripts/topology.sh          # lance A, B, C et D dans la session tmux "mesh"
./scripts/topology.sh add 5    # ajoute E au maillage en marche
tmux attach -t mesh            # Ctrl+B puis 0 à 4 pour changer de nœud, Ctrl+B d pour sortir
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

## Maillage BATMAN-adv (étape 2)

- **Noyau** : le fragment `mesh.cfg` (rangé depuis l'étape 5 dans la feature `recipes-kernel/linux/files/mesh-kmeta/features/mesh/`) intègre au noyau (`=y`) BATMAN-adv et les options des étapes suivantes (bridge et VLAN, nftables, MACsec, netem), pour ne recompiler le noyau qu'une fois. Le bridge est intégré lui aussi : avec `BRIDGE=m` et `BATMAN_ADV=y`, le Kconfig de BATMAN-adv désactiverait son optimisation multicast.
- **batctl 2025.4** : version alignée sur BATMAN-adv du noyau 6.18 (`/sys/module/batman_adv/version`), recette écrite dans cette couche (absente d'oe-core et de meta-openembedded pour wrynose).
- **systemd-networkd** : `50-bat0.netdev` crée `bat0` (algorithme BATMAN IV) ; `50-mesh-link.network` rattache les cartes `e1000` à `bat0`, sans adresse IP, avec un MTU de 1532 (valeur conseillée par le noyau pour l'en-tête BATMAN-adv) ; `50-bat0.network` donne à `bat0` son adresse IPv6 lien-local ; ses autres adresses viennent de `node-identity` (étape 3). Le préfixe `50-` passe avant le `71-default.network` généré par `ip=dhcp`.

```bash
batctl n          # voisins directs
batctl o          # tous les nœuds connus et le meilleur prochain saut (*) vers chacun
batctl tr <MAC>   # chemin suivi vers un nœud
```

## Tests de l'étape 2 (30/11/2026)

| Test | Action | Résultat |
| --- | --- | --- |
| Options du noyau | `kernel_configcheck`, puis lecture du `.config` | 12 options sur 15 intégrées ; `NF_CONNTRACK`, `NFT_CT` et `NFT_REJECT` restent en module (redéfinies par un autre fragment de linux-yocto, à traiter à l'étape 5) |
| Support dans le noyau | `ip link add … type batadv`, `bridge vlan_filtering 1`, `macsec` | Les trois types d'interface sont créés ; BATMAN-adv 2025.4 |
| batctl | `batctl -v` | `batctl 2025.4 [batman-adv: 2025.4]` |
| Configuration automatique | `networkctl` sur les 4 nœuds | cartes de maillage `enslaved configured`, `bat0` `degraded configured` (lien-local seulement) |
| Voisins | `batctl n` sur les 4 nœuds | 2 voisins chacun, ceux du losange |
| Relais | `batctl tr` de A vers C | 2 sauts : B, puis C ; chemin de secours par D connu (`batctl o`) |
| Panne d'un relais | `batctl ping -i 0.2 -c 300` de A vers C, arrêt brutal du relais B au bout de 10 s | 1 paquet perdu sur 300 (coupure d'environ 0,2 s, à la résolution du test) ; le chemin repasse par D |

Pourquoi la bascule est si rapide : à chaque message de C (toutes les secondes) reçu par D, BATMAN IV inscrit un 0 dans la fenêtre de qualité des autres voisins pour C, c'est-à-dire B (fenêtre de 5 valeurs, `bat_iv_ogm.c`). La qualité du chemin par B passe donc sous celle du chemin par D dès le message suivant de C.

## Adressage et découverte (étape 3)

**Pas de serveur DHCP.** Un serveur d'adresses serait un point unique de panne : un nœud qui le perd de vue, ou un groupe de nœuds coupé du reste, n'aurait plus d'adresse. Chaque nœud calcule donc ses adresses lui-même, à partir de son identifiant (tiré de sa MAC de maillage). Il n'y a rien à négocier.

**Double pile sur `bat0`**, écrite par `node-identity` dans des compléments de configuration (`/run/systemd/network/50-bat0.*.d/`) avant le démarrage de networkd :

| Adresse | Exemple (node-1) | Rôle |
| --- | --- | --- |
| IPv4 `10.99.0.N/24` | `10.99.0.1` | compatibilité avec les outils et équipements qui ne parlent qu'IPv4 |
| IPv6 ULA `fd25:803c:29e7::N/64` | `fd25:803c:29e7::1` | adresse cible : préfixe privé tiré au hasard (RFC 4193), stable d'un démarrage à l'autre |
| IPv6 lien-local | `fe80::ff:fe00:100` | prévisible : `bat0` reçoit la MAC `02:00:00:00:<id>:00`, dont l'adresse découle (EUI-64) |

- **Détection des doublons** : en IPv4, ACD (RFC 5227), activée par `DuplicateAddressDetection=ipv4` (désactivée par défaut dans networkd) ; en IPv6, DAD (RFC 4862), toujours active.
- **Découverte par mDNS (avahi)** : avahi n'écoute et ne s'annonce que sur `bat0` (`allow-interfaces=bat0`), jamais sur l'interface d'administration. Chaque nœud annonce le service `_meshd._udp` sous son nom ; le port 4242 est réservé au démon `meshd` de l'étape 4.
- **Noms** : `node-N.local` se résout dans n'importe quel programme grâce à nss-mdns (`mdns4_minimal` dans `/etc/nsswitch.conf`), en IPv4. L'adresse IPv6 s'obtient avec `avahi-resolve -6`.

```bash
avahi-browse -tpr _meshd._udp       # services meshd annoncés sur le maillage
ping node-3.local                   # nom résolu par mDNS (IPv4)
avahi-resolve -6 -n node-3.local    # adresse IPv6 (ULA) d'un nœud
```

Deux corrections trouvées en mesurant l'arrivée d'un nœud :

- **`busybox-syslog` retiré** : son `syslogd` remplace au démarrage la socket de journald (`/dev/log`). Selon l'ordre de démarrage, les messages d'avahi partaient dans le journal (node-1) ou dans `/var/log/messages` (node-5). Les deux images l'écartent avec `BAD_RECOMMENDATIONS`.
- **Anti-boucle BLA de BATMAN-adv coupée** (`BridgeLoopAvoidance=false` dans `50-bat0.netdev`) : elle ne sert que si plusieurs nœuds sont reliés par un pont au même réseau local, ce qui n'est le cas d'aucun nœud. Active, elle empêche un nœud qui démarre d'envoyer du multicast (mDNS, NDP, ARP) pendant 20 à 30 s, le temps de 3 périodes de 10 s (`BATADV_BLA_WAIT_PERIODS`, `bridge_loop_avoidance.c`) : c'était la demi-minute perdue à chaque arrivée.

## Tests de l'étape 3 (30/11 et 01/12/2026)

| Test | Action | Résultat |
| --- | --- | --- |
| Adresses | ping de node-1 vers les autres nœuds en IPv4, en ULA et en lien-local | réponses dans les trois cas |
| Doublon IPv6 | même adresse ULA donnée à un deuxième nœud | adresse marquée `dadfailed`, jamais utilisée |
| Doublon IPv4 | même adresse IPv4 donnée à un deuxième nœud | conflit détecté (`IPv4ACD: Conflict`), adresse jamais posée ; voir les limites |
| avahi limité à `bat0` | journal d'avahi | groupes mDNS rejoints sur `bat0.IPv4` et `bat0.IPv6` seulement |
| Découverte | `avahi-browse -tpr _meshd._udp` sur node-1 | les 4 nœuds, en IPv4 et en IPv6, port 4242 |
| Noms | de chaque nœud vers les 3 autres : `ping node-N.local` et `avahi-resolve -6` | 12 paires sur 12, en IPv4 et en IPv6, sans forcer le multicast (`batctl mff` désactivé) |
| Journaux | lignes d'avahi, avant et après le retrait de `busybox-syslog` | avant : dans le journal sur node-1, dans `/var/log/messages` sur node-5 ; après : dans le journal sur les 4 nœuds, plus de `syslogd` |
| BLA | sur node-3, BLA coupée puis remise, puis chaque seconde : voisins IPv6 oubliés et ping de node-1 | `OK` au premier essai, puis 22 s d'échecs (de +3 à +24 s), puis `OK` |
| Arrivée d'un nœud | E démarré pendant que A, B, C et D tournent ; node-1, à deux sauts, note l'heure de chaque événement | tableau ci-dessous |

Arrivée de E, comptée à partir du moment où node-1 voit E dans BATMAN-adv :

| Événement vu par node-1 | BLA active (2 mesures) | BLA coupée |
| --- | --- | --- |
| ping IPv4 | +7 s / +9 s | +10 s |
| service `_meshd._udp` de E trouvé (mDNS) | +33 s / +35 s | +6 s |
| ping `node-5.local` | +35 s / +38 s | +8 s |
| ping IPv6 (ULA) | +30 s / +39 s | +10 s |

- La précision est d'un tour de tests, soit 5 à 8 s : « +6 à +10 s » veut dire « au premier ou au deuxième tour ».
- node-1 voit E 1 à 2 s après l'activation du lien de E vers D : la propagation dans le maillage est rapide. Le reste est le démarrage de E sous émulation, environ 2 min 15 s entre son lancement et ses liens actifs.

## Démon meshd (étape 4)

Comme `iotd`, `meshd` a un fichier de configuration (`/etc/meshd.conf`), des messages JSON, un arrêt propre et un service systemd. Il est écrit en **C++20** avec **Qt 6.12 LTS** (Qt Core et Qt Network) et compilé avec CMake (`inherit qt6-cmake`).

**Qt sans interface graphique.** Les nœuds n'ont pas d'écran : `recipes-qt/qtbase/qtbase_%.bbappend` réduit qtbase à `journald zlib` (`PACKAGECONFIG:class-target`). L'image n'a ni Qt Gui ni Qt Widgets, et les messages de Qt vont directement dans journald. L'écran de supervision de l'étape 6 tourne sur le PC, en dehors des nœuds.

| Fichier (`src/`) | Rôle |
| --- | --- |
| `main.cpp` | options (`--config`, `--identity`, `--state`), assemblage, journal des arrivées et des pertes, export de l'état |
| `config.*` | lecture de `/etc/meshd.conf` (`clé = valeur`) ; une erreur indique le fichier, la ligne et la cause |
| `identity.*` | identifiant et nom du nœud, lus dans `/run/node-identity/env` (étape 1) |
| `signalwatcher.*` | arrêt propre sur `SIGTERM` et `SIGINT` (`signalfd`, lu dans la boucle d'événements de Qt) |
| `heartbeat.*` | envoi et réception des messages de vie (`QUdpSocket`) |
| `message.*` | format des messages : écriture et lecture du JSON, contrôle de chaque champ |
| `peertable.*` | table des pairs : arrivées, pertes, doublons, redémarrages |

`config`, `identity`, `message` et `peertable` forment la bibliothèque `meshdcore`, sans socket ni signal système : c'est elle que vérifient les tests unitaires.

### Messages de vie

Toutes les 2 s (`interval` dans `/etc/meshd.conf`), chaque nœud envoie un datagramme JSON d'environ 150 octets, en UDP multicast IPv6, au groupe `ff12::fd00:4242`, port 4242, sur `bat0` :

```json
{"v":1,"id":3,"name":"node-3","boot":3800634559,"seq":42,"uptime":185,"interval":2,
 "subnets":["10.3.0.0/16"],"pos":{"lat":45.031655,"lon":4.998878}}
```

- **Les champs** :
  - `v` : version du format.
  - `boot` : tiré au hasard à chaque démarrage de `meshd`.
  - `seq` : numéro du message, qui repart de 1 à chaque démarrage.
  - `uptime` : temps depuis le démarrage du nœud.
  - `interval` : période d'envoi de l'émetteur.
  - `subnets` : réseaux internes du nœud, prévus pour un routage entre nœuds, pas encore en place (voir les limites).
  - `pos` : position simulée.
- **Le groupe `ff12::fd00:4242`** :
  - `ff1` : adresse non permanente (bit T à 1, RFC 4291), comme l'exige la RFC 3307 pour une adresse choisie localement ;
  - `2` : portée limitée au lien, c'est-à-dire au maillage, puisque `bat0` est un seul lien Ethernet virtuel ;
  - `fd00:4242` : identifiant de groupe dans la plage « Private Use » (`0xFD000000` à `0xFDFFFFFF`) que la RFC 10028 réserve aux déploiements isolés.
- **BATMAN-adv** annonce l'abonnement au groupe (MAC `33:33:fd:00:42:42`) dans sa table de traduction (`batctl tg`), comme pour mDNS.
- **Un message refusé** : mal formé, d'une autre version, ou avec un champ hors de ses limites. Il est signalé dans le journal.
- **Au démarrage**, si `bat0` n'existe pas encore, `meshd` réessaie toutes les 2 s. Chaque problème n'est signalé qu'une fois, puis son retour à la normale.

### Table des pairs

| Message reçu | Décision |
| --- | --- |
| premier message d'un nœud | **rejoint** |
| même `boot`, `seq` plus grand | accepté ; un saut dans les numéros est compté en messages manqués |
| même `boot`, même `seq` | doublon, rejeté |
| même `boot`, `seq` plus petit | message ancien, rejeté |
| `boot` du démarrage précédent | message ancien arrivé en retard, rejeté |
| nouveau `boot` | **a redémarré** ; ou **rejoint** s'il était perdu |
| aucun message pendant 3,5 périodes | **perdu** |

- **Un pair est perdu après 3 messages manqués.** Un message est manqué s'il n'est pas arrivé à mi-chemin du suivant : avec une période de 2 s, cela fait 7 s après le dernier message. La table est vérifiée deux fois par seconde, et le délai suit la période annoncée par chaque pair.
- **Le journal** (`journalctl -u meshd`) garde les arrivées, les pertes et les redémarrages.
- **L'état complet** est exporté dans `/run/meshd/peers.json` à chaque changement. Pour chaque pair, il contient :
  - son dernier message et son adresse ;
  - son état, `up` ou `lost` ;
  - l'heure de son dernier message (`last_seen`) ;
  - les compteurs `received`, `missed` et `rejected`.

  Le fichier est écrit sous un autre nom puis renommé (`QSaveFile`) : un lecteur ne voit jamais un fichier à moitié écrit.

### Service et isolation

- **Service systemd** :
  - relance 5 s après un plantage (`Restart=on-failure`), au plus 5 démarrages par heure ;
  - `/run/meshd` est créé au démarrage et supprimé à l'arrêt (`RuntimeDirectory`).
- **Compte dédié `meshd`**, créé pendant la construction de l'image par la classe `useradd`, sans mot de passe, ni dossier personnel, ni shell de connexion.
- **Isolation** :
  - aucune capacité root (`CapabilityBoundingSet=` vide, `NoNewPrivileges`) ;
  - système de fichiers en lecture seule, sauf `/run/meshd` (`ProtectSystem=strict`) ;
  - `/home`, `/tmp` et `/dev` privés ;
  - noyau, horloge et nom d'hôte protégés ;
  - filtre d'appels système : `@system-service`, sans `@privileged` ni `@resources` ;
  - aucune mémoire à la fois inscriptible et exécutable ;
  - sockets limités à `AF_UNIX`, `AF_NETLINK`, `AF_INET` et `AF_INET6`.
- **Note d'exposition** de `systemd-analyze security` : **9,4 (UNSAFE) → 1,3 (OK)**. Les points qui restent ouverts :
  - l'accès au réseau, qui est le rôle de `meshd` ;
  - `PrivateUsers` ;
  - `IPAddressDeny`, puisque le filtrage IP est prévu avec nftables ;
  - des fichiers lisibles par tous, ce qui est voulu pour `peers.json`.

```bash
systemd-analyze security --offline=true recipes-mesh/meshd/files/meshd.service   # sur le PC
journalctl -u meshd                    # sur un nœud : arrivées, pertes, redémarrages
cat /run/meshd/peers.json              # état complet de la table
```

Pour voir chaque message envoyé et reçu, lancer `meshd` à la main, service arrêté :

```bash
systemctl stop meshd
QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES="meshd.*.debug=true" meshd --state /tmp/peers.json
```

### Tests unitaires (sur le PC)

Il y a 48 cas Qt Test, dans `recipes-mesh/meshd/files/meshd/tests/` :
- configuration : 11 ;
- messages : 25 ;
- table des pairs : 12.

Le temps est simulé : la table reçoit l'heure en paramètre, et aucun test n'attend.

```bash
sudo apt-get install cmake qt6-base-dev     # Qt 6.4 d'Ubuntu 24.04
cmake -S recipes-mesh/meshd/files/meshd -B /tmp/meshd-tests -DMESHD_TESTS=ON
cmake --build /tmp/meshd-tests -j$(nproc)
ctest --test-dir /tmp/meshd-tests --output-on-failure
```

**Piste suivante** : remplacer ce protocole maison par un intergiciel standard de publication et d'abonnement, **DDS ou Zenoh**, qui apporte la découverte, la qualité de service et la sécurité.

## Tests de l'étape 4 (01 et 02/12/2026)

| Test | Action | Résultat |
| --- | --- | --- |
| Qt sans interface graphique | bibliothèques Qt de l'image | Qt 6.12.1 : Core, Network, Concurrent, Sql, Test et Xml ; aucune bibliothèque Gui ni Widgets |
| Tests unitaires | `ctest` sur le PC (Qt 6.4) | 48 cas sur 48 réussis, en 9 ms au total |
| Efficacité des tests unitaires | 4 erreurs introduites une à une dans le code : perte à 3 périodes, doublon accepté, ancien démarrage accepté, `boot` sur 33 bits accepté | chacune fait échouer au moins un test |
| Arrêt propre | `SIGTERM` | `arrêt demandé (SIGTERM)`, puis `meshd arrêté proprement` |
| Relance sur plantage | `kill -9` | relancé par systemd 5 s plus tard, avec un nouveau PID |
| Arrêt normal | `systemctl stop meshd` | `inactive`, code de sortie 0, pas de relance |
| Plantages répétés | configuration invalide | `failed` au bout de 5 démarrages (`Start request repeated too quickly`) ; repart après correction et `systemctl reset-failed` |
| Abonnement au groupe | `batctl tg` sur node-1 | 3 entrées `33:33:fd:00:42:42` : node-2, node-3 et node-4 |
| Messages | `meshd` en mode détaillé sur node-1, pendant 7 s | un envoi toutes les 2 s ; reçus de node-2, de node-4 et de node-3 (à deux sauts), numéros sans trou |
| Chaque nœud voit les autres | journal et `peers.json` sur les 4 nœuds | 3 pairs `up` sur chaque nœud, adresses `fe80::ff:fe00:N00%bat0` |
| Arrêt de `meshd` sur node-3 | `systemctl stop meshd`, puis `start` | perdu chez node-1 7,02 s après son dernier message ; `/run/meshd` supprimé ; rejoint 0,9 s après le redémarrage |
| Redémarrage rapide de `meshd` sur node-2 | `systemctl restart meshd` | `node-2 a redémarré (uptime 310 s)` chez node-1, 1,4 s après |
| Coupure de node-3 | arrêt brutal de sa machine QEMU | `node-3 perdu` chez node-1, node-2 et node-4, 7,3 à 7,5 s après son dernier message |
| Retour de node-3 | relance de sa machine (`topology.sh add 3`) | `node-3 rejoint le maillage` chez les trois autres, 104 s après la relance (démarrage du système émulé compris), à 0,16 s d'écart entre eux |
| Compteurs | `peers.json` après les redémarrages | `missed` 0 et `rejected` 0 pour chaque pair |
| Compte et isolation | `/etc/passwd`, `/proc/<pid>/status` | `meshd` tourne sous le compte `meshd` (UID 994) ; `CapEff` et `CapBnd` à 0, `NoNewPrivs` 1, `Seccomp` 2 |
| Note d'exposition | `systemd-analyze security --offline=true` | 9,4 (UNSAFE) → 1,3 (OK) |
| Taille | `ls -l /usr/bin/meshd`, `df -m /` | `meshd` : 95 Ko ; image de développement : 112 Mo utilisés sur 144, 21 Mo libres |

**Une correction trouvée en testant.** Avec les seuls sockets `AF_UNIX`, `AF_NETLINK` et `AF_INET6`, les adresses des pairs perdaient leur suffixe `%bat0` : elles devenaient inutilisables pour joindre un pair précis. En effet, pour retrouver le nom d'une interface à partir de son numéro, Qt ouvre un socket IPv4 et appelle `ioctl(SIOCGIFNAME)`, et systemd refusait ce socket. `AF_INET` est donc autorisé. La note ne change pas, puisque IPv4 et IPv6 comptent pour un seul point.

## Switch logiciel (étape 5)

Chaque nœud porte un **switch logiciel**, l'équivalent Linux d'un switch administrable. Des équipements y sont branchés (sources vidéo, calculateur, postes d'affichage) et répartis en deux VLAN. Le maillage relie les switchs des nœuds entre eux, comme un câble trunk. Le switch n'envoie chaque flux vidéo qu'aux postes qui le regardent, et fait passer les commandes avant la vidéo quand un lien sature.

| Fonction d'un switch administrable | Ici | Fichiers (`recipes-networking/mesh-switch-config/files/`) |
| --- | --- | --- |
| VLAN 802.1Q | bridge `br0` avec filtrage VLAN : VLAN 10 (commande) et VLAN 20 (vidéo) ; aucun VLAN par défaut sur un nouveau port | `60-br0.netdev`, `60-br0.network` |
| Ports d'accès et ports trunk | profil choisi par le nom de l'interface : `cmd-*` accès VLAN 10, `vid-*` accès VLAN 20, `trk-*` trunk VLAN 10 et 20 sans VLAN natif | `70-port-commande.network`, `70-port-video.network`, `70-port-trunk.network` |
| Liaison entre switchs | le maillage sert de trunk : `bat0.10` et `bat0.20` sont des ports de `br0` ; le trafic sans étiquette de `bat0` (meshd, avahi, `10.99.0.N`) reste le VLAN natif | `61-bat0.*.netdev`, `70-port-maillage-*.network`, `bat0-trunk.conf` |
| IGMP snooping et querier | VLAN par VLAN, le switch étant querier (IGMPv2) | `mesh-switch-mcast` et son service |
| Départ immédiat (*immediate leave*) | `FastLeave=yes` sur les ports d'équipement | `70-port-*.network` |
| Qualité de service | priorité selon le port ou le VLAN, 3 files à priorité stricte par port | `mesh-switch-qos`, `90-mesh-switch-qos.rules` |

- **systemd-networkd configure le switch** : le bridge, ses VLAN et les profils de port, appliqués dès qu'une interface apparaît. Deux scripts font ce qu'il ne sait pas faire :
  - **`mesh-switch-mcast`** règle le snooping VLAN par VLAN (networkd ne le règle que pour tout le bridge). Son service attend que networkd ait configuré `br0` (`systemd-networkd-wait-online`) ;
  - **`mesh-switch-qos`** pose le classement et les files d'un port. Une règle udev le lance dès qu'un port apparaît.
- **Un réseau IP par VLAN pour tout le maillage** : `10.10.<nœud>.<n>/16` pour la commande, `10.20.<nœud>.<n>/16` pour la vidéo. Les adresses sont fixes : pas de DHCP, puisque plusieurs serveurs sur un même VLAN étendu se contrediraient.
- **MTU des liens de maillage : 1536 octets** (1532 + 4 octets d'étiquette 802.1Q). Une trame de 1500 octets étiquetée traverse BATMAN-adv sans être fragmentée.
- **Pas de boucle** : chaque switch n'a qu'un port vers le maillage, et BATMAN-adv choisit un chemin unique. Pas de spanning tree, et la BLA reste coupée (étape 3).
- **Noyau** : les options du maillage forment maintenant une *feature* du noyau (`mesh.scc`, ajoutée par `KERNEL_FEATURES`). Elle s'applique après les fragments de linux-yocto, qui ne peuvent donc plus la défaire : `NF_CONNTRACK`, `NFT_CT`, `NFT_REJECT` et `NFT_REJECT_INET`, restés en module à l'étape 2, sont intégrés. S'y ajoutent les 13 options du switch : IGMP snooping, files `prio`, `ets`, `htb` et `tbf`, classement (`clsact`, `flower`, `matchall`) et actions (`skbedit`, `vlan`, `gact`, `mirred`).

### Équipements simulés (image de développement)

Le service `mesh-lan-sim` crée au démarrage 6 équipements par nœud. Chacun est un espace de noms réseau, relié à `br0` par une paire veth.

| Équipement | Port du switch | Profil | Adresses (nœud N) |
| --- | --- | --- | --- |
| `cam1`, `cam2` : sources vidéo | `vid-cam1`, `vid-cam2` | accès VLAN 20 | `10.20.N.1`, `10.20.N.2` |
| `calc` : calculateur | `cmd-calc` | accès VLAN 10 | `10.10.N.1` |
| `poste1` à `poste3` : postes d'affichage | `trk-poste1` à `trk-poste3` | trunk | `10.10.N.11` à `13` et `10.20.N.11` à `13` |

Un poste reçoit la vidéo (VLAN 20) et envoie des commandes (VLAN 10) : il gère lui-même ses VLAN, avec une interface étiquetée par VLAN (`eth0.10`, `eth0.20`) sur un seul câble.

**Depuis l'étape 6**, chaque équipement a aussi une adresse IPv6 par VLAN, dans le préfixe ULA du maillage : `fd25:803c:29e7:<VLAN>::<N>:<n>/64`, par exemple `fd25:803c:29e7:20::1:1` pour `cam1` de node-1. Au démarrage, `mesh-lan-sim` écrit l'inventaire des équipements, de leur port et de leurs adresses dans `/run/mesh-lan-sim/devices.json`, pour l'écran de supervision.

**La vidéo est simulée** par des flux UDP multicast à débit constant (`iperf2`), un groupe par source : `239.1.1.1` pour `cam1`, `239.1.1.2` pour `cam2`. Le switch ne lit que les en-têtes (VLAN, groupe, priorité) : pour lui, c'est de la vidéo. Les tests utilisent 1 Mbit/s par flux.

### Multicast : IGMP snooping

- **Snooping** : le switch lit les abonnements IGMP des postes et n'envoie chaque groupe qu'aux ports abonnés, au lieu de l'inonder sur tout le VLAN.
- **Querier** : le switch interroge régulièrement les postes sur leurs abonnements. **Sans querier, le bridge Linux inonde le VLAN**, même pour les groupes dont il connaît les abonnés : c'est ce qu'a montré le premier essai (tableau des tests).
- **Départ immédiat** : un seul équipement par port, donc dès qu'un poste quitte un groupe, son port cesse de le recevoir.

### Qualité de service

| Où | Quoi |
| --- | --- |
| À l'entrée de chaque port | priorité **6** pour la commande (`cmd-*`, `bat0.10`, VLAN 10 d'un trunk), **4** pour la vidéo (`vid-*`, `bat0.20`, VLAN 20 d'un trunk), sur le modèle des priorités 802.1p |
| À la sortie de chaque port d'équipement | `htb` limite le débit du port (1 Gbit/s, comme un port Gigabit) ; en dessous, `prio` sert 3 files dans l'ordre : priorités 6 et 7 (commande), 4 et 5 (vidéo), puis le reste |

`mesh-switch-qos <port> [débit]` repose la configuration d'un port ; un débit plus bas simule un lien lent, ce que fait le test.

```bash
bridge vlan show                    # VLAN de chaque port
bridge vlan global show vid 20      # snooping et querier du VLAN 20
bridge mdb show                     # abonnements multicast, par groupe, port et VLAN
tc -s class show dev trk-poste1     # files du port de poste1 et leurs compteurs
mesh-lan-sim status                 # équipements simulés et leurs adresses
ip netns exec calc ping 10.10.3.1   # du calculateur de node-1 à celui de node-3
```

## Tests de l'étape 5 (03/12/2026)

| Test | Action | Résultat |
| --- | --- | --- |
| Ordre des options du noyau | `kernel_configcheck`, `config.queue`, `.config` | `features/mesh/mesh.cfg` appliqué en dernier (après `netfilter` et `nf_tables`) ; `NF_CONNTRACK`, `NFT_CT`, `NFT_REJECT`, `NFT_REJECT_INET` passent de `m` à `y` ; les 13 options du switch à `y` |
| Switch | `ip -d link show br0`, `networkctl` | `vlan_filtering 1`, `vlan_default_pvid 0`, `stp_state 0` ; chaque port `configured` par son profil dès son branchement |
| Isolation des VLAN | ping entre deux équipements du même sous-réseau IP, l'un dans le VLAN 20, l'autre dans le VLAN 10 | 0/2 ; dans le même VLAN : 2/2 ; à travers un port trunk : 2/2 |
| Étiquette 802.1Q | capture de la même requête ping des deux côtés du switch | port d'accès : IPv4, 98 octets ; câble du trunk : 802.1Q, 102 octets, `vlan 20, p 0` |
| Équipements simulés | `mesh-lan-sim` au démarrage, puis `systemctl restart mesh-lan-sim` | 6 équipements, 9 adresses ; pings accès vers trunk et trunk vers trunk : 2/2 ; service rejouable |
| Trunk par le maillage | `calc` de node-1 vers `calc` de node-3 (deux sauts) ; `cam1` de node-1 vers `poste2` de node-4 | 3/3 et 3/3 |
| VLAN natif | `peers.json` de `meshd` sur node-1 | 3 pairs `up` : le trafic sans étiquette du maillage est inchangé |
| VLAN dans BATMAN-adv | `batctl tg` sur node-1 | 11 adresses MAC des VLAN 10 et 20 annoncées par node-4 : 9 interfaces d'équipements, plus `bat0.10` et `bat0.20` |
| MTU | ping de 1500 octets de `calc` (node-1) vers `calc` (node-3), compteur `frag_tx` de `batctl s` | 3/3, 0 fragment |
| IGMP snooping | 2 flux de 5 s à 1 Mbit/s, paquets envoyés par le switch sur chaque port | tableau ci-dessous |
| Changement de flux | `poste2` quitte le groupe de `cam2` pour celui de `cam1` | dans `bridge mdb`, l'ancien abonnement a disparu moins de 3 s après |
| Service du snooping au démarrage | 4 nœuds | `active`, querier actif sur les VLAN 10 et 20 ; `br0` prêt 37 à 121 s après le lancement du service |
| Configuration de la QoS | après démarrage, sans intervention | règle udev appliquée aux 8 ports (6 équipements, `bat0.10`, `bat0.20`), files `htb` et `prio` en place, 0 erreur dans le journal d'udev |
| Qualité de service | 10 pings de `calc` vers `poste1` (VLAN 10), pendant que le port de `poste1`, bridé à 1,5 Mbit/s, reçoit 2 flux vidéo (2 Mbit/s) | tableau ci-dessous |

Paquets envoyés par le switch de node-1 sur chaque port, pendant des flux de 5 s (environ 450 paquets par flux) :

| Phase | `vid-cam2` | `cmd-calc` | `trk-poste1` | `trk-poste2` | `trk-poste3` |
| --- | --- | --- | --- | --- | --- |
| 1. seul `poste1` abonné au flux de `cam1` | 1 | 0 | **448** | 1 | 1 |
| 2. `poste1` et `poste3` sur `cam1`, `poste2` sur `cam2` | 3 | 0 | **450** | **449** | **450** |
| 3. snooping coupé sur le VLAN 20, flux de `cam1` | 448 | 0 | 448 | 448 | 448 |

- Les 1 à 3 paquets des ports non abonnés ne sont pas de la vidéo : ce sont des paquets de service du réseau.
- `cmd-calc` reste à 0 : le VLAN 10 ne reçoit jamais la vidéo.
- **Sans querier** (premier essai : le service du snooping avait abandonné trop tôt, voir plus bas), en phase 2, chaque poste recevait **907 paquets**, c'est-à-dire les deux flux.

Temps de réponse des commandes (10 pings de `calc` vers `poste1`) :

| Situation | Reçus | min / moyen / max |
| --- | --- | --- |
| Lien normal, sans vidéo | 10/10 | 3,0 / 7,1 / 18,8 ms |
| Lien saturé, QoS active | 10/10 | 3,4 / 11,2 / 19,9 ms |
| Lien saturé, QoS coupée (une seule file) | 10/10 | 1 418 / 3 487 / 5 398 ms |

Avec la QoS, la file des commandes a envoyé 15 paquets et celle de la vidéo 1 891, sans aucune perte. La vidéo prend tout le débit restant, et prend du retard quand le lien sature.

**Deux corrections trouvées en testant :**

- **Le service du snooping abandonnait trop tôt.** Il attendait `br0` 30 s au plus, alors que networkd, sous émulation, a mis jusqu'à 101 s à le configurer. Le service attend maintenant `br0` avec `systemd-networkd-wait-online` (10 min au plus), sans consommer de processeur : les 30 essais en avaient pris 20 s.
- **`mesh-lan-sim` ne pouvait pas redémarrer** (`File exists`) : le noyau supprime un espace de noms en différé. Le script supprime d'abord la paire veth, ce qui est immédiat.

## Écran de supervision (étape 6)

L'écran montre en direct l'état du maillage et des switchs : les nœuds en ligne, la qualité de chaque lien, les ports, les flux vidéo, les adresses et les alertes. Il tourne sur le PC. Chaque nœud lui fournit son état par un petit démon, `mesh-statusd`.

```
PC                                               nœud N (QEMU)
meshview ── TCP 127.0.0.1:(2300 + N) ── QEMU ──► eth0 (administration), port 4243 ──► mesh-statusd
(Qt Quick, un relevé toutes les 2 s)                                                  ├── /run/meshd/peers.json
                                                                                      ├── /run/mesh-lan-sim/devices.json
                                                                                      └── batctl, bridge, ip (5 s au plus)
```

### mesh-statusd, sur chaque nœud

| Point | Choix |
| --- | --- |
| Lancement | par `mesh-status.socket`, à la première connexion ; le socket n'écoute que sur la carte d'administration (`BindToDevice=eth0`) ; le démon s'arrête seul après 2 min sans connexion |
| Réponse | un document JSON sur une ligne, puis la connexion se ferme |
| Fraîcheur | `peers.json` et l'inventaire sont relus à chaque connexion ; `batctl`, `bridge` et `ip` sont relancés au plus toutes les 5 s, en arrière-plan. Le démon répond avec les sorties précédentes : seule la première connexion attend les outils |
| Compte | utilisateur temporaire (`DynamicUser`), avec un seul droit, `CAP_NET_ADMIN`, que le noyau exige pour lire les tables de BATMAN-adv ; bac à sable systemd complet |
| Code | C++20 et Qt 6 (Core, Network), dans `recipes-mesh/mesh-status/files/mesh-statusd/` |

| Champ du document | Source |
| --- | --- |
| `meshd` | `/run/meshd/peers.json` : pairs, état, position simulée, compteurs |
| `addresses` | `ip -j addr show dev bat0` : adresses IPv4, IPv6 ULA et lien-local du nœud |
| `devices` | `/run/mesh-lan-sim/devices.json` : équipements, port et adresses (image de développement) |
| `originators` | `batctl meshif bat0 oj` : voisins et qualité des liens (tq) |
| `vlans`, `mdb` | `bridge -j vlan show`, `bridge -j mdb show` : VLAN des ports et abonnements multicast |
| `ports` | `ip -j -s link show master br0` : ports du switch, état et compteurs |
| `tools_age_ms` | âge des sorties des outils |

- **Un démon qui reste lancé**, plutôt qu'un programme par connexion : sous émulation, un service lancé à chaque connexion mettait 4,4 à 6,5 s à répondre. Le démon répond en 0,1 à 0,3 s.
- **Une partie absente ou mal formée** vaut `null` (`meshd`) ou une liste vide, sans empêcher l'envoi du reste.
- **L'inventaire des équipements** : un switch de niveau 2 ne connaît pas les adresses IP des équipements, seulement leurs MAC. `mesh-lan-sim` relève donc les adresses dans chaque équipement au démarrage, et `mesh-statusd` les transmet. Sur du matériel, ce serait le plan d'adressage.

### meshview, sur le PC

| Onglet | Contenu |
| --- | --- |
| Synoptique | chaque nœud dans un coin, dessiné comme son switch : les sources (caméras, calculateur) à gauche, les postes à droite, avec leurs adresses IPv6, l'état et le trafic de chaque port. Les liens du maillage portent leur tq dans chaque sens. À droite, les détails du nœud choisi |
| Nœuds | joignable ou non par l'écran, état dans le maillage avec les nœuds qui le voient en ligne ou perdu, temps de fonctionnement, messages manqués, âge des données |
| Switch et vidéo | ports du nœud choisi (équipement, rôle, VLAN, état, débits entrant et sortant) et abonnements multicast, regroupés par groupe, dont ceux envoyés par le maillage |
| Alertes | nœud perdu, revenu, redémarré, injoignable par l'écran ; acquittement et filtre |

- **L'état d'un nœud dans le maillage** vient de ce qu'en disent les autres nœuds, par leur `meshd`. Seuls comptent les témoins dont l'écran a reçu un document récent (moins de 20 s).
- **Les alertes** sont déduites des changements d'état, depuis le lancement de l'écran. Une même alerte constatée par plusieurs nœuds en moins de 60 s n'en fait qu'une, avec la liste de ses témoins ; 500 alertes au plus. Un pair qui réapparaît dans la table d'un nœud ne compte comme « a rejoint » que si aucun autre témoin à jour ne le voit déjà en ligne : sinon, c'est ce nœud qui vient de redémarrer et qui redécouvre ses pairs.
- **Les débits** sont la différence des compteurs entre deux relevés, datés par le nœud.
- **La disposition** est fixe : le premier nœud en haut à gauche, puis dans le sens des aiguilles d'une montre ; au-delà de quatre, au centre.

```bash
sudo apt-get install cmake qt6-base-dev qt6-declarative-dev qml6-module-qtqml qml6-module-qtquick-window \
    qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-shapes   # Qt 6.4 d'Ubuntu 24.04
cmake -S tools/meshview -B ~/meshview-build -DMESHVIEW_TESTS=ON
cmake --build ~/meshview-build -j$(nproc)
ctest --test-dir ~/meshview-build --output-on-failure
QT_QPA_PLATFORM=xcb ~/meshview-build/meshview     # nœuds 1 à 5 sur 127.0.0.1:2301 à 2305
```

- `QT_QPA_PLATFORM=xcb` : sous WSLg, pour avoir une barre de titre.
- Options : `--nodes 1=127.0.0.1:2301,…`, `--interval` (en secondes), `--node` et `--tab` (affichage au démarrage), `--capture image.png --capture-delay 30`.
- **Sans QEMU** : `python3 tools/meshview/rejeu.py` rejoue des documents relevés sur les nœuds (ports 2401 à 2404), avec des flux simulés, et peut simuler la panne d'un nœud (`--panne 3:20:60`).

Tests unitaires (Qt Test), sur le PC :
- `mesh-statusd` : assemblage du document et replis, identité du nœud, cache des outils ;
- `meshview` : lecture des documents, sur 8 documents réels relevés sur les nœuds ; fusion des témoins, liens et alertes, avec un temps simulé ; dialogue avec un faux `mesh-statusd` (document, refus, fermeture sans données, nœud muet).

## Tests de l'étape 6 (03 au 08/12/2026)

| Test | Action | Résultat |
| --- | --- | --- |
| Tests unitaires | `ctest` sur le PC (Qt 6.4) | tous réussis ; totaux de Qt Test : `mesh-statusd` 13 + 9 + 6, `meshview` 19 + 19 + 6 |
| Efficacité des tests unitaires | 2 erreurs remises une à une dans le code : fausse alerte « a rejoint » après un redémarrage, lecture d'un socket fermé | chacune fait échouer son test |
| Temps de réponse | document demandé depuis le PC, à froid puis à chaud | premier document en 9,6 à 14,7 s (démarrage du démon et premiers outils), puis 0,11 à 0,29 s ; 10,9 s après l'arrêt du démon au bout de 2 min sans connexion |
| Port réservé à l'écran | connexion au port 4243 depuis node-1 lui-même (`127.0.0.1`) et depuis node-2 par le maillage (`10.99.0.1`) | `Connection refused` dans les deux cas |
| Compte et isolation | `/proc/<pid>/status` | UID 64255 (temporaire), `CapEff` 0x1000 (`CAP_NET_ADMIN` seul), `NoNewPrivs` 1, `Seccomp` 2 |
| Note d'exposition | `systemd-analyze security` | 1,8 (OK) |
| Adresses | inventaire et document de node-1 | 6 équipements, en IPv4 et en IPv6 ; `bat0` : `10.99.0.1`, `fd25:803c:29e7::1`, `fe80::ff:fe00:100` |
| IPv6 entre équipements | `ping6` de `calc` (node-1) vers `calc` (node-3), par le maillage | 3/3, 8 à 35 ms |
| Multicast à travers le maillage | `poste1` de node-2 abonné au flux de `cam1` de node-1 (1 Mbit/s, 150 s) | abonnement appris par node-1 sur `bat0.20` ; 11 889 datagrammes reçus sur 11 889, 0 % de pertes ; 162 dans le désordre (1,4 %) |
| Même flux, dans le nœud | `poste1` de node-1 | 11 889 sur 11 889, 1 dans le désordre |
| Unicast à travers le maillage | `calc` de node-1 vers `calc` de node-3 (VLAN 10, 2 Mbit/s, 150 s, deux sauts) | 24 036 sur 24 036, 0 % de pertes ; 117 dans le désordre (0,5 %) |
| Câble d'un poste coupé | `ip link set trk-poste3 down`, puis `up` | abonnement retiré aussitôt ; de nouveau abonné en 10 s au plus (vérifié toutes les 5 s) : le switch interroge un port dès qu'il revient |
| Poste qui quitte le flux | arrêt du récepteur de `poste1` | abonnement retiré en moins d'1 s (départ immédiat) |
| Panne d'un nœud | arrêt brutal de la machine de node-3 | « ne répond plus à l'écran » 1 s après, « perdu » 7 s après, constaté par node-1, node-2 et node-4 dans une seule alerte |
| Retour du nœud | `topology.sh add 3`, flux en cours | répond à l'écran 4 min 37 s après la relance ; « a rejoint » et « a redémarré » 6 min 05 s après ; aucune fausse alerte pour les autres nœuds |
| Redémarrage de `meshd` | `systemctl stop meshd` sur node-3 pendant 30 s, puis `start` | 3 alertes : perdu, rejoint, redémarré (6 avant la correction ci-dessous) |
| Synoptique | capture pendant les flux (image en tête de ce README) | `calc` de node-1 émet 2,0 Mbit/s et celui de node-3 reçoit 1,9 Mbit/s ; les caméras de node-1 émettent environ 1 Mbit/s ; `poste1` de node-2 reçoit le flux de `cam1` |

- **Les émetteurs n'atteignaient pas leur débit** pendant la première minute, sous la charge de l'émulation : 850 kbit/s au lieu de 1 Mbit/s pour la vidéo, 1,64 au lieu de 2 Mbit/s pour la commande. Les récepteurs ont reçu tout ce qui a été envoyé.
- **Les paquets de service du switch** (interrogations IGMP, toutes les 125 s) apparaissent à l'écran comme quelques dizaines de bit/s, sur tous les ports d'un nœud en même temps.

**Quatre corrections trouvées en testant :**

- **Le socket de `mesh-statusd` échouait au démarrage** (`Dependency failed`). `BindToDevice=eth0` le fait dépendre de la carte `eth0`, que systemd attend 90 s au plus ; sous émulation, c'était trop court. Le socket est maintenant lancé quand la carte apparaît (`WantedBy=sys-subsystem-net-devices-eth0.device`).
- **Un programme par connexion était trop lent** (4,4 à 6,5 s sous émulation, dont environ 2,5 s pour le bac à sable de systemd) : remplacé par le démon, qui garde les sorties des outils 5 s.
- **Fausses alertes « a rejoint »** : après un redémarrage de `meshd`, la table des pairs du nœud repart vide, et chaque pair redécouvert donnait une alerte. Corrigé par la règle des témoins à jour, avec deux tests.
- **Avertissement `QIODevice::read … device not open`** : après un délai dépassé, la coupure de la connexion relisait un socket déjà fermé. Corrigé, avec un test qui échoue si l'avertissement revient.

## Limites

- Tout est simulé sous QEMU, sur un seul PC : pas de radio ni de matériel réel pour l'instant.
- Poky est une distribution de référence, pas de production : un produit aurait sa propre distribution.
- L'image principale n'a encore aucun compte utilisable. `meshd` tourne déjà sous un compte dédié et isolé ; le reste du durcissement (pare-feu, services inutiles, X11 et GLib) arrive à l'étape 7.
- Testé uniquement sous Ubuntu 24.04 / WSL2.
- Pas de KVM sur ce PC (virtualisation imbriquée indisponible sous WSL2) : les nœuds sont émulés et mettent environ 2 minutes à démarrer, un peu plus quand cinq nœuds tournent.
- Les liens sont des tunnels UDP locaux, sans pertes ni latence réalistes (elles seront simulées avec netem à l'étape 8).
- Une image démarrée sans carte de maillage n'a pas d'identité : `node-identity` échoue volontairement, ce qui se voit dans `systemctl --failed`.
- La mesure de bascule est une mesure unique, faite au niveau BATMAN-adv (`batctl ping`) faute d'adressage IP (étape 3) ; elle sera répétée et automatisée à l'étape 8.
- Au démarrage, la détection des doublons (ACD, DAD) et la vérification du nom par avahi passent avant que les cartes de maillage rejoignent `bat0` : sous émulation, networkd les configure environ 40 s après avoir créé `bat0`. Elles ne voient alors aucun autre nœud. Elles ne protègent vraiment qu'une adresse ajoutée quand le maillage tourne déjà. Les adresses restent uniques par construction, puisqu'elles viennent de la MAC.
- En cas de conflit IPv4, networkd 259 recommence le sondage ACD sans fin, environ 5 fois par seconde, sans avertissement dans le journal au niveau par défaut.
- Les programmes ordinaires résolvent `node-N.local` en IPv4 seulement (`mdns4_minimal`) ; l'IPv6 passe par `avahi-resolve -6`.
- La BLA est coupée parce qu'aucun réseau local n'est relié au maillage par plus d'un nœud : à l'étape 5, chaque nœud a son propre switch et ses propres équipements. Si un même réseau local était un jour relié par deux nœuds, il faudrait la remettre sur ces nœuds (et accepter la demi-minute sans multicast au démarrage), ou router au lieu de relier par un pont.
- Deux retards observés juste après le démarrage des nœuds viennent probablement de la même BLA, sans avoir été re-mesurés : un premier ping IPv6 en échec (étape 3, adressage) et un mDNS IPv4 muet au premier test de découverte.
- Le serveur SSH (dropbear) crée sa clé à la première connexion : environ 8 s sous émulation. Une première connexion avec un délai court (`ConnectTimeout=5`) peut échouer ; la suivante passe.
- Les messages de vie de `meshd` ne sont ni signés ni chiffrés. Un équipement branché sur le maillage peut se faire passer pour un nœud, ou rejouer d'anciens messages : `meshd` ne rejette que ceux du démarrage précédent. La signature HMAC arrive à l'étape 7.
- Deux nœuds de même identifiant ne seraient pas repérés par `meshd`. L'identifiant reste unique par construction, puisqu'il vient de la MAC.
- La position des nœuds est simulée : chacun tourne sur un cercle d'environ 200 m. Il n'y a pas de GPS.
- Qt coûte environ 15 Mo dans l'image, dont 14,4 Mo pour le paquet qtbase. Ce paquet apporte aussi Qt Sql, Xml, Concurrent et Test, que `meshd` n'utilise pas. Il reste 22 Mo libres sur 149 Mo dans l'image de développement (étape 5).
- X11 et GLib sont encore dans l'image, à retirer à l'étape 7 :
  - libx11 (1,3 Mo), tirée par l'option x11 de dbus ;
  - GLib (4,7 Mo), tirée par shared-mime-info.
- Les tests unitaires tournent avec le Qt 6.4 d'Ubuntu, et non avec le Qt 6.12 de l'image. Le code compile avec les deux, mais les tests ne sont pas encore lancés dans Yocto (ptest).
- L'isolation de `meshd` n'utilise ni `PrivateUsers` ni `IPAddressDeny`. `AF_INET` n'est autorisé que parce que Qt en a besoin pour retrouver le nom d'une interface.

- Le switch est logiciel : chaque trame passe par le processeur du nœud, sans puce de commutation. Les flux n'ont été testés qu'à 1 Mbit/s, sous émulation.
- La vidéo est simulée par des flux UDP à débit constant ; il n'y a ni caméra, ni codec, ni écran.
- Les ports sont des paires veth, qui n'ont pas de débit propre : le débit d'un port est simulé par `htb` (1 Gbit/s), et la congestion du test par un port bridé à 1,5 Mbit/s.
- Le multicast à travers le trunk n'a été testé qu'à l'étape 6, avec un seul abonné distant, à 1 Mbit/s. Chaque nœud est querier de ses VLAN, et les switchs des nœuds se voient tous par le maillage : l'élection d'un seul querier entre eux n'a pas été vérifiée. Le snooping MLD (IPv6) n'a pas été testé, alors que les équipements ont des adresses IPv6 depuis l'étape 6.
- La QoS classe par port et par VLAN seulement, sans lire la priorité 802.1p ni le DSCP des trames. Les files sont à priorité stricte : un équipement qui inonderait le VLAN 10 bloquerait la vidéo, faute de limite de débit sur la file des commandes. Les files pondérées (`ets`) ne sont pas utilisées.
- La priorité ne traverse pas le maillage : les trames du trunk portent la priorité 802.1p 0, et le nœud qui les reçoit les reclasse selon leur VLAN. Aucune file par priorité n'est configurée sur les liens du maillage.
- Pas de spanning tree, d'agrégation de liens (LACP), de miroir de port (le noyau a `mirred`, mais rien n'est configuré) ni de limitation des diffusions.
- Le routage entre nœuds n'est pas fait : les VLAN sont prolongés au niveau 2 à travers le maillage, et les réseaux annoncés dans le champ `subnets` de `meshd` ne sont pas encore routés. nftables est dans le noyau, mais aucun pare-feu n'est configuré.
- Les équipements simulés n'existent que dans l'image de développement. Dans l'image principale, les ports `cmd-*`, `vid-*` et `trk-*` attendent de vraies interfaces portant ces noms.

- Le lien entre l'écran et les nœuds est en clair : TCP sans authentification ni chiffrement. Le port n'écoute que sur la carte d'administration, que QEMU ne redirige que vers `127.0.0.1` du PC. L'authentification et le chiffrement de ce lien arrivent à l'étape 7.
- Les ports `2300 + id` sont propres au banc de test (redirection de QEMU) ; sur du matériel, l'écran joindrait les nœuds par un réseau d'administration.
- Les alertes sont déduites par l'écran depuis son lancement, et ne sont pas gardées ; elles ne portent que sur les nœuds, pas sur les ports. L'historique d'un nœud est dans `journalctl -u meshd`.
- Une alerte est restée inexpliquée : pendant les flux, node-3 a vu node-2 perdu puis revenu 2 s plus tard, seul de cet avis. Son journal a été effacé par un redémarrage avant d'être lu.
- L'écran reconnaît un nœud à sa MAC de maillage (`02:00:00:00:<id>:<voisin>`), une convention du banc de test.
- Après 2 min sans connexion, `mesh-statusd` s'arrête. Le document suivant demande 10 à 15 s, et plus de 20 s sous la charge des flux : l'écran montre alors le nœud injoignable jusqu'à la réponse suivante.
- `mesh-statusd` a besoin de `CAP_NET_ADMIN`, un droit large, pour lire les tables de BATMAN-adv.
- Les adresses des équipements viennent de l'inventaire écrit au démarrage par `mesh-lan-sim`, pas d'une lecture en direct.
- Le synoptique est pensé pour quatre nœuds, un par coin ; les suivants se placent au centre. La position simulée n'apparaît que dans les détails d'un nœud.
- `meshview` n'a été essayé qu'avec le Qt 6.4 d'Ubuntu 24.04, sous WSLg.
- À travers le maillage, 0,5 à 1,4 % des datagrammes arrivent dans le désordre, contre presque aucun dans un nœud. La cause n'a pas été vérifiée.
- Les flux n'ont été mesurés qu'à 1 et 2 Mbit/s, pendant 150 s. Sous la charge des flux, ou les quatre ensemble juste après un build, les nœuds ont mis jusqu'à 4 min 37 s et 7 min 15 s à démarrer.

## Licence

MIT, voir [LICENSE](LICENSE).
