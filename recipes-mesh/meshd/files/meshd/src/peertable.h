// Table des pairs : les autres nœuds entendus sur le maillage.
// Les heures sont passées en paramètre (nowMs, horloge monotone en ms) :
// les tests unitaires peuvent ainsi simuler le temps qui passe sans attendre.
#pragma once

#include "message.h"

#include <QDateTime>
#include <QHostAddress>
#include <QJsonArray>
#include <QMap>
#include <QObject>

#include <optional>

struct Peer
{
    Message last;                       // dernier message accepté
    QHostAddress address;               // adresse d'où il est venu
    qint64 lastSeenMs = 0;              // heure de réception (horloge monotone)
    bool up = true;                     // false : pair perdu
    std::optional<quint32> previousBoot; // démarrage précédent, s'il y en a eu un
    quint64 received = 0;               // messages acceptés
    quint64 missed = 0;                 // trous dans les numéros de séquence
    quint64 rejected = 0;               // doublons et messages anciens
};

class PeerTable : public QObject
{
    Q_OBJECT

public:
    // Un pair est perdu après 3 messages manqués. Un message est « manqué »
    // s'il n'est pas arrivé à mi-chemin du suivant : avec une période de 2 s,
    // le pair est donc perdu 3,5 × 2 = 7 s après son dernier message.
    static constexpr int MissedMessages = 3;

    enum class Update { Joined, Accepted, Restarted, Duplicate, Old };

    explicit PeerTable(QObject *parent = nullptr);

    // Prend en compte un message reçu ; dit ce qui en a été fait
    Update update(const Message &msg, const QHostAddress &from, qint64 nowMs);
    // Marque perdus les pairs devenus silencieux ; à appeler régulièrement
    void expire(qint64 nowMs);

    const QMap<int, Peer> &peers() const { return m_peers; }
    static qint64 lostAfterMs(const Peer &peer);
    // État de la table pour /run/meshd/peers.json
    QJsonArray toJson(qint64 nowMs, const QDateTime &nowUtc) const;

signals:
    void peerJoined(const Peer &peer);      // nouveau pair, ou pair perdu qui revient
    void peerLost(const Peer &peer);
    void peerRestarted(const Peer &peer);   // meshd ou le nœud a redémarré
    void changed();                         // la table a changé

private:
    QMap<int, Peer> m_peers;                // rangés par identifiant
};
