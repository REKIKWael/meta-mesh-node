# Variante de développement : la même image, plus un accès root facile.
require mesh-node-image.bb

# Lève le refus posé par l'image principale
MESH_FORBIDDEN_FEATURES = ""

SUMMARY = "Mesh node image, development variant: root without password, SSH (dropbear)"

# Root sans mot de passe (console et SSH) et serveur SSH dropbear.
# Développement uniquement : ne jamais livrer cette image.
IMAGE_FEATURES += " \
    empty-root-password \
    allow-empty-password \
    allow-root-login \
    ssh-server-dropbear \
"

# Outils de diagnostic : réseau (ip -br...), maillage (batctl), découverte (avahi-browse)
IMAGE_INSTALL += "iproute2 batctl avahi-utils"

# Étape 5 : switch (commandes bridge et tc), flux de test et vidéo simulée
# en multicast (iperf2), capture des étiquettes VLAN et des messages IGMP (tcpdump)
IMAGE_INSTALL += "iproute2-bridge iproute2-tc iperf2 tcpdump"

# Étape 5 : équipements simulés sur le switch (sources vidéo, calculateur, postes)
IMAGE_INSTALL += "mesh-lan-sim"
