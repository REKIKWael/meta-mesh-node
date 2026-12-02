// Message de vie échangé entre nœuds (format JSON, version 1).
// Exemple : {"v":1,"id":3,"name":"node-3","boot":3800634559,"seq":42,"uptime":185,
//            "interval":2,"subnets":["10.3.0.0/16"],"pos":{"lat":45.031655,"lon":4.998878}}
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>

struct Message
{
    static constexpr int Version = 1;   // champ "v" : version du format

    int id = 0;             // identifiant du nœud, 1 à 99
    QString name;           // node-<id>
    quint32 boot = 0;       // tiré au hasard à chaque démarrage de meshd
    quint64 seq = 0;        // numéro du message, 1 au démarrage de meshd
    qint64 uptime = 0;      // temps depuis le démarrage du nœud, en s
    int interval = 0;       // période d'envoi de l'émetteur, en s (1 à 60)
    QStringList subnets;    // réseaux internes du nœud
    double lat = 0;         // position simulée, en degrés
    double lon = 0;

    QJsonObject toJsonObject() const;
    QByteArray toJson() const;          // JSON compact, prêt à envoyer

    // Lit un message reçu. Renvoie std::nullopt (« pas de message ») si ce n'est
    // pas du JSON de version 1 ou si un champ manque ou sort de ses limites.
    static std::optional<Message> fromJson(const QByteArray &data);
};
