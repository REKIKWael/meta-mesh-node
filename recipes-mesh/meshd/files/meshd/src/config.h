// Configuration de meshd, lue dans un fichier texte « clé = valeur »
// (même format que /etc/iotd.conf). Une clé absente garde sa valeur par défaut.
#pragma once

#include <QString>

struct Config
{
    QString interface = QStringLiteral("bat0"); // interface du maillage
    quint16 port = 4242;                        // port UDP des messages
    int intervalMs = 2000;                      // période des messages de vie

    // Lit le fichier. En cas d'erreur, renvoie false et décrit le problème
    // dans *error : fichier, numéro de ligne et cause.
    bool load(const QString &path, QString *error);
};
