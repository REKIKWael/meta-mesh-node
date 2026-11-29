# Variante de développement : la même image, plus un accès root facile.
require mesh-node-image.bb

SUMMARY = "Mesh node image, development variant: root without password, SSH (dropbear)"

# Root sans mot de passe (console et SSH) et serveur SSH dropbear.
# Développement uniquement : ne jamais livrer cette image.
IMAGE_FEATURES += " \
    empty-root-password \
    allow-empty-password \
    allow-root-login \
    ssh-server-dropbear \
"
