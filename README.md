# meta-mesh-node

Couche Yocto pour un **réseau maillé de nœuds mobiles**, sans serveur central : des nœuds Linux embarqués qui se découvrent, se relaient et accueillent un nouveau nœud tout seuls.

Projet personnel (novembre-décembre 2026). Yocto Project **6.0 « Wrynose » (LTS)**, cible **qemux86-64**, distribution de référence **Poky** avec **systemd**. Tout tourne sous QEMU, sur un seul PC.

Le démon `meshd` reprend la logique d'`iotd` ([meta-iot-gateway](https://github.com/REKIKWael/meta-iot-gateway)), réécrite en C++ avec Qt.

## État du projet

| Étape | Contenu | État |
| --- | --- | --- |
| 0 | Couche, image principale et variante de développement, build reproductible | Terminée (29/11/2026) |
| 1 | Plusieurs nœuds QEMU reliés en losange | Terminée (29/11/2026) |
| 2 | Maillage BATMAN-adv | Terminée (30/11/2026) |
| 3 | Adressage et découverte sans serveur (mDNS) | Terminée (01/12/2026) |
| 4 | Démon meshd en C++ / Qt, échanges pair à pair | Terminée (02/12/2026) |
| 5 | Switch logiciel, VLAN et routage | Prévue |
| 6 | Sécurité : MACsec, HMAC, image durcie | Prévue |
| 7 | Scénarios de test automatisés et mesures | Prévue |
| 8 | Écran de supervision Qt Quick | Prévue |

## Contenu

```
meta-mesh-node/
├── conf/layer.conf                  # dépend de core, meta-oe, meta-networking, meta-qt6
├── recipes-core/images/
│   ├── mesh-node-image.bb           # image principale, sans options de développement
│   └── mesh-node-image-dev.bb       # même image + root sans mot de passe + SSH (dropbear) + iproute2, batctl, avahi-utils
├── recipes-core/node-identity/      # nom d'hôte, identifiant et adresses de bat0 déduits de la MAC de maillage
├── recipes-connectivity/avahi/      # avahi limité à bat0 et annonce du service _meshd._udp
├── recipes-kernel/linux/            # fragment mesh.cfg : BATMAN-adv, bridge/VLAN, nftables, MACsec, netem
├── recipes-mesh/meshd/              # démon meshd (C++20, Qt 6), service systemd isolé, tests Qt Test
├── recipes-networking/
│   ├── batctl/                      # outil d'administration de BATMAN-adv (2025.4)
│   └── mesh-network-config/         # bat0 et cartes de maillage configurées par systemd-networkd
├── recipes-qt/qtbase/               # Qt sans interface graphique, journaux vers journald
└── scripts/
    ├── build.sh                     # sources figées, configuration et build
    ├── run-node.sh                  # lance un nœud QEMU et ses liens
    └── topology.sh                  # lance les quatre nœuds en losange dans tmux, ajoute le nœud 5 en marche
```

- **`mesh-node-image`** : système minimal (base de `core-image-minimal`) avec avahi, la résolution des noms `.local` et le démon `meshd`, compte root verrouillé, pas de serveur SSH. La recette **refuse** les options qui ouvrent l'accès root (`empty-root-password`, `allow-empty-password`, `allow-root-login`, `serial-autologin-root`), même si elles arrivent par `EXTRA_IMAGE_FEATURES` dans `local.conf` : l'image est alors ignorée, avec un message clair.
- **`mesh-node-image-dev`** : reprend l'image principale avec `require` et ajoute root sans mot de passe et dropbear. Pour le développement et les tests uniquement.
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
- Une carte de maillage `e1000` par voisin, de MAC `02:00:00:00:<id>:<voisin>`, et une carte d'administration `virtio` (slirp), avec SSH sur le port `2200 + id` du PC.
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

- **Noyau** : le fragment `recipes-kernel/linux/files/mesh.cfg` intègre au noyau (`=y`) BATMAN-adv et les options des étapes suivantes (bridge et VLAN, nftables, MACsec, netem), pour ne recompiler le noyau qu'une fois. Le bridge est intégré lui aussi : avec `BRIDGE=m` et `BATMAN_ADV=y`, le Kconfig de BATMAN-adv désactiverait son optimisation multicast.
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

**Qt sans interface graphique.** Les nœuds n'ont pas d'écran : `recipes-qt/qtbase/qtbase_%.bbappend` réduit qtbase à `journald zlib` (`PACKAGECONFIG:class-target`). L'image n'a ni Qt Gui ni Qt Widgets, et les messages de Qt vont directement dans journald. L'écran de supervision de l'étape 8 tournera sur un poste à part.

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
  - `subnets` : réseaux internes du nœud, routés à l'étape 5.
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

## Limites

- Tout est simulé sous QEMU, sur un seul PC : pas de radio ni de matériel réel pour l'instant.
- Poky est une distribution de référence, pas de production : un produit aurait sa propre distribution.
- L'image principale n'a encore aucun compte utilisable. `meshd` tourne déjà sous un compte dédié et isolé ; le reste du durcissement (pare-feu, services inutiles, X11 et GLib) arrive à l'étape 6.
- Testé uniquement sous Ubuntu 24.04 / WSL2.
- Pas de KVM sur ce PC (virtualisation imbriquée indisponible sous WSL2) : les nœuds sont émulés et mettent environ 2 minutes à démarrer, un peu plus quand cinq nœuds tournent.
- Les liens sont des tunnels UDP locaux, sans pertes ni latence réalistes (elles seront simulées avec netem à l'étape 7).
- Une image démarrée sans carte de maillage n'a pas d'identité : `node-identity` échoue volontairement, ce qui se voit dans `systemctl --failed`.
- La mesure de bascule est une mesure unique, faite au niveau BATMAN-adv (`batctl ping`) faute d'adressage IP (étape 3) ; elle sera répétée et automatisée à l'étape 7.
- Au démarrage, la détection des doublons (ACD, DAD) et la vérification du nom par avahi passent avant que les cartes de maillage rejoignent `bat0` : sous émulation, networkd les configure environ 40 s après avoir créé `bat0`. Elles ne voient alors aucun autre nœud. Elles ne protègent vraiment qu'une adresse ajoutée quand le maillage tourne déjà. Les adresses restent uniques par construction, puisqu'elles viennent de la MAC.
- En cas de conflit IPv4, networkd 259 recommence le sondage ACD sans fin, environ 5 fois par seconde, sans avertissement dans le journal au niveau par défaut.
- Les programmes ordinaires résolvent `node-N.local` en IPv4 seulement (`mdns4_minimal`) ; l'IPv6 passe par `avahi-resolve -6`.
- La BLA est coupée parce qu'aucun nœud n'est relié par un pont à un réseau local. Si, à l'étape 5, plusieurs nœuds relient le même réseau local au maillage, il faudra la remettre sur ces nœuds (et accepter la demi-minute sans multicast au démarrage), ou router au lieu de relier par un pont.
- Deux retards observés juste après le démarrage des nœuds viennent probablement de la même BLA, sans avoir été re-mesurés : un premier ping IPv6 en échec (étape 3, adressage) et un mDNS IPv4 muet au premier test de découverte.
- Le serveur SSH (dropbear) crée sa clé à la première connexion : environ 8 s sous émulation. Une première connexion avec un délai court (`ConnectTimeout=5`) peut échouer ; la suivante passe.
- Les messages de vie de `meshd` ne sont ni signés ni chiffrés. Un équipement branché sur le maillage peut se faire passer pour un nœud, ou rejouer d'anciens messages : `meshd` ne rejette que ceux du démarrage précédent. La signature HMAC arrive à l'étape 6.
- Deux nœuds de même identifiant ne seraient pas repérés par `meshd`. L'identifiant reste unique par construction, puisqu'il vient de la MAC.
- La position des nœuds est simulée : chacun tourne sur un cercle d'environ 200 m. Il n'y a pas de GPS.
- Qt coûte environ 15 Mo dans l'image, dont 14,4 Mo pour le paquet qtbase. Ce paquet apporte aussi Qt Sql, Xml, Concurrent et Test, que `meshd` n'utilise pas. Il reste 21 Mo libres sur 144 Mo dans l'image de développement.
- X11 et GLib sont encore dans l'image, à retirer à l'étape 6 :
  - libx11 (1,3 Mo), tirée par l'option x11 de dbus ;
  - GLib (4,7 Mo), tirée par shared-mime-info.
- Les tests unitaires tournent avec le Qt 6.4 d'Ubuntu, et non avec le Qt 6.12 de l'image. Le code compile avec les deux, mais les tests ne sont pas encore lancés dans Yocto (ptest).
- L'isolation de `meshd` n'utilise ni `PrivateUsers` ni `IPAddressDeny`. `AF_INET` n'est autorisé que parce que Qt en a besoin pour retrouver le nom d'une interface.

## Licence

MIT, voir [LICENSE](LICENSE).
