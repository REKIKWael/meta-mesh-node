#pragma once

#include <QByteArray>
#include <QString>

// Sorties brutes des trois outils lancés par le démon (voir toolrunner.h)
struct ToolOutputs {
    QByteArray originators;     // batctl meshif bat0 oj
    QByteArray bridge;          // bridge -j -batch - : « vlan show » puis « mdb show », un document par ligne
    QByteArray ports;           // ip -j -s link show master br0
};

// Document JSON envoyé à l'écran de supervision, sur une ligne :
//   {"v":1,"id":…,"name":…,"meshd":{…}|null,"originators":[…],"vlans":[…],
//    "mdb":[…],"ports":[…],"tools_age_ms":…}
// Chaque partie est vérifiée : une partie absente ou mal formée vaut null
// (meshd) ou [] (les autres), sans empêcher l'envoi du reste.
// toolsAgeMs : âge des sorties des outils, -1 si elles n'existent pas encore.
QByteArray buildDocument(int id, const QString &name, const QByteArray &peersJson,
                         const ToolOutputs &tools, qint64 toolsAgeMs);
