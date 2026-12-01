// Identité du nœud, écrite au démarrage par le service node-identity
// dans /run/node-identity/env (NODE_ID=3, NODE_NAME=node-3).
#pragma once

#include <QString>

struct Identity
{
    int id = 0;         // 1 à 99, déduit de la MAC de maillage
    QString name;       // node-<id>

    // Lit le fichier. En cas d'erreur, renvoie false et décrit le problème dans *error.
    bool load(const QString &path, QString *error);
};
