#pragma once

#include <QByteArray>
#include <QString>

// Identité du nœud, lue dans /run/node-identity/env (étape 1) :
//   NODE_ID=<1 à 99>
//   NODE_NAME=node-<id>
// Fichier absent ou incomplet : id 0 et nom « inconnu », pour que le
// document reste utilisable (meshd y donne aussi l'identité du nœud).
struct Identity {
    int id = 0;
    QString name = QStringLiteral("inconnu");

    static Identity fromEnvText(const QByteArray &text);
    static Identity load(const QString &path);
};
