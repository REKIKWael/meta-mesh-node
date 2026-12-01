# Qt sans interface graphique sur les nœuds : meshd n'utilise que Qt Core et
# Qt Network. Par défaut, qtbase ferait entrer dans l'image toute la pile
# graphique de Poky (Mesa avec LLVM, X11, Wayland, ICU, polices).
#   journald : qDebug(), qInfo()... écrivent dans le journal de systemd
#   zlib     : zlib du système plutôt que la copie incluse dans Qt
# Seul qtbase de la cible change : qtbase-native (moc, rcc) reste complet.
PACKAGECONFIG:class-target = "journald zlib"
