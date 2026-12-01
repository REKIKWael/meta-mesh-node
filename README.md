# meta-mesh-node

Couche Yocto pour un **réseau maillé de nœuds mobiles**, sans serveur central : des nœuds Linux embarqués qui se découvrent, se relaient et accueillent un nouveau nœud tout seuls.

Projet personnel (novembre-décembre 2026). Yocto Project **6.0 « Wrynose » (LTS)**, cible **qemux86-64**, distribution de référence **Poky** avec **systemd**. Tout tourne sous QEMU, sur un seul PC.

Le démon `meshd` (étape 4) reprendra la logique d'`iotd` ([meta-iot-gateway](https://github.com/REKIKWael/meta-iot-gateway)), réécrite en C++ avec Qt.

## État du projet

| Étape | Contenu | État |
| --- | --- | --- |
| 0 | Couche, image principale et variante de développement, build reproductible | Terminée (29/11/2026) |
| 1 | Plusieurs nœuds QEMU reliés en losange | Terminée (29/11/2026) |
| 2 | Maillage BATMAN-adv | Terminée (30/11/2026) |
| 3 | Adressage et découverte sans serveur (mDNS) | Terminée (01/12/2026) |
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
│   └── mesh-node-image-dev.bb       # même image + root sans mot de passe + SSH (dropbear) + iproute2, batctl, avahi-utils
├── recipes-core/node-identity/      # nom d'hôte, identifiant et adresses de bat0 déduits de la MAC de maillage
├── recipes-connectivity/avahi/      # avahi limité à bat0 et annonce du service _meshd._udp
├── recipes-kernel/linux/            # fragment mesh.cfg : BATMAN-adv, bridge/VLAN, nftables, MACsec, netem
├── recipes-networking/
│   ├── batctl/                      # outil d'administration de BATMAN-adv (2025.4)
│   └── mesh-network-config/         # bat0 et cartes de maillage configurées par systemd-networkd
└── scripts/
    ├── build.sh                     # sources figées, configuration et build
    ├── run-node.sh                  # lance un nœud QEMU et ses liens
    └── topology.sh                  # lance les quatre nœuds en losange dans tmux, ajoute le nœud 5 en marche
```

- **`mesh-node-image`** : système minimal (base de `core-image-minimal`) avec avahi et la résolution des noms `.local`, compte root verrouillé, pas de serveur SSH. La recette **refuse** les options qui ouvrent l'accès root (`empty-root-password`, `allow-empty-password`, `allow-root-login`, `serial-autologin-root`), même si elles arrivent par `EXTRA_IMAGE_FEATURES` dans `local.conf` : l'image est alors ignorée, avec un message clair.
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

## Limites

- Tout est simulé sous QEMU, sur un seul PC : pas de radio ni de matériel réel pour l'instant.
- Poky est une distribution de référence, pas de production : un produit aurait sa propre distribution.
- L'image principale n'a encore aucun compte utilisable : le durcissement complet (utilisateur dédié, pare-feu, services retirés) arrive à l'étape 6.
- Testé uniquement sous Ubuntu 24.04 / WSL2.
- Pas de KVM sur ce PC (virtualisation imbriquée indisponible sous WSL2) : les nœuds sont émulés et mettent environ 2 minutes à démarrer, un peu plus quand cinq nœuds tournent.
- Les liens sont des tunnels UDP locaux, sans pertes ni latence réalistes (elles seront simulées avec netem à l'étape 7).
- Une image démarrée sans carte de maillage n'a pas d'identité : `node-identity` échoue volontairement, ce qui se voit dans `systemctl --failed`.
- La mesure de bascule est une mesure unique, faite au niveau BATMAN-adv (`batctl ping`) faute d'adressage IP (étape 3) ; elle sera répétée et automatisée à l'étape 7.
- Au démarrage, la détection des doublons (ACD, DAD) et la vérification du nom par avahi passent avant que les cartes de maillage rejoignent `bat0` : sous émulation, networkd les configure environ 40 s après avoir créé `bat0`. Elles ne voient alors aucun autre nœud. Elles ne protègent vraiment qu'une adresse ajoutée quand le maillage tourne déjà. Les adresses restent uniques par construction, puisqu'elles viennent de la MAC.
- En cas de conflit IPv4, networkd 259 recommence le sondage ACD sans fin, environ 5 fois par seconde, sans avertissement dans le journal au niveau par défaut.
- Les programmes ordinaires résolvent `node-N.local` en IPv4 seulement (`mdns4_minimal`) ; l'IPv6 passe par `avahi-resolve -6`.
- Le port 4242 du service `_meshd._udp` est annoncé mais rien n'y répond encore : `meshd` arrive à l'étape 4.
- La BLA est coupée parce qu'aucun nœud n'est relié par un pont à un réseau local. Si, à l'étape 5, plusieurs nœuds relient le même réseau local au maillage, il faudra la remettre sur ces nœuds (et accepter la demi-minute sans multicast au démarrage), ou router au lieu de relier par un pont.
- Deux retards observés juste après le démarrage des nœuds viennent probablement de la même BLA, sans avoir été re-mesurés : un premier ping IPv6 en échec (étape 3, adressage) et un mDNS IPv4 muet au premier test de découverte.
- Le serveur SSH (dropbear) crée sa clé à la première connexion : environ 8 s sous émulation. Une première connexion avec un délai court (`ConnectTimeout=5`) peut échouer ; la suivante passe.

## Licence

MIT, voir [LICENSE](LICENSE).
