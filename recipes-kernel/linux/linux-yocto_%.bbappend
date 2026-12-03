# Options réseau du nœud de maillage, sous forme de feature du noyau.
#
# Un simple fragment dans SRC_URI (file://mesh.cfg) est appliqué AVANT les
# features de KERNEL_FEATURES : features/netfilter/netfilter.scc, ajoutée par
# la recette (KERNEL_EXTRA_FEATURES), remettait alors NF_CONNTRACK, NFT_CT et
# NFT_REJECT en module. Une feature ajoutée ici à KERNEL_FEATURES passe après
# celles de la recette : nos options sont appliquées en dernier.
#
# type=kmeta : dossier de métadonnées du noyau (features .scc et fragments .cfg),
# ajouté aux chemins de recherche des features.
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
SRC_URI += "file://mesh-kmeta;type=kmeta;destsuffix=mesh-kmeta"
KERNEL_FEATURES:append = " features/mesh/mesh.scc"
