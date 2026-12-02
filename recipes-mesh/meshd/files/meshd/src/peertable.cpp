#include "peertable.h"

#include <QDebug>
#include <QLoggingCategory>

// Journal détaillé (un message par doublon ou message ancien), désactivé par défaut.
// Pour l'activer : QT_LOGGING_RULES="meshd.peers.debug=true"
Q_LOGGING_CATEGORY(lcPeers, "meshd.peers", QtInfoMsg)

PeerTable::PeerTable(QObject *parent)
    : QObject(parent)
{
}

qint64 PeerTable::lostAfterMs(const Peer &peer)
{
    const qint64 period = qint64(peer.last.interval) * 1000;   // période annoncée par le pair
    return MissedMessages * period + period / 2;
}

PeerTable::Update PeerTable::update(const Message &msg, const QHostAddress &from, qint64 nowMs)
{
    auto it = m_peers.find(msg.id);
    if (it == m_peers.end()) {                  // premier message de ce pair
        Peer peer;
        peer.last = msg;
        peer.address = from;
        peer.lastSeenMs = nowMs;
        peer.received = 1;
        it = m_peers.insert(msg.id, peer);
        emit peerJoined(*it);
        emit changed();
        return Update::Joined;
    }

    Peer &peer = *it;                           // référence : on modifie l'entrée de la table
    Update result = Update::Accepted;

    if (msg.boot == peer.last.boot) {
        // Même démarrage : le numéro de séquence doit augmenter
        if (msg.seq <= peer.last.seq) {
            ++peer.rejected;
            const bool duplicate = msg.seq == peer.last.seq;
            qCDebug(lcPeers).noquote() << peer.last.name << (duplicate ? "doublon" : "message ancien")
                                       << "seq" << msg.seq << "rejeté";
            return duplicate ? Update::Duplicate : Update::Old;
        }
        peer.missed += msg.seq - peer.last.seq - 1;
    } else if (msg.boot == peer.previousBoot) {
        // Message du démarrage précédent, arrivé en retard
        ++peer.rejected;
        qCDebug(lcPeers).noquote() << peer.last.name << "message d'un démarrage précédent rejeté";
        return Update::Old;
    } else {
        // Nouveau démarrage : la séquence repart de 1
        peer.previousBoot = peer.last.boot;
        result = Update::Restarted;
    }

    peer.last = msg;
    peer.address = from;
    peer.lastSeenMs = nowMs;
    ++peer.received;

    if (!peer.up) {
        peer.up = true;
        result = Update::Joined;
        emit peerJoined(peer);
    } else if (result == Update::Restarted) {
        emit peerRestarted(peer);
    }
    emit changed();
    return result;
}

void PeerTable::expire(qint64 nowMs)
{
    for (Peer &peer : m_peers) {
        if (peer.up && nowMs - peer.lastSeenMs > lostAfterMs(peer)) {
            peer.up = false;
            emit peerLost(peer);
            emit changed();
        }
    }
}

QJsonArray PeerTable::toJson(qint64 nowMs, const QDateTime &nowUtc) const
{
    QJsonArray list;
    for (const Peer &peer : m_peers) {
        QJsonObject entry = peer.last.toJsonObject();
        entry.remove(u"v");
        entry.insert(u"state", peer.up ? QStringLiteral("up") : QStringLiteral("lost"));
        entry.insert(u"address", peer.address.toString());
        // Heure du dernier message : l'heure actuelle moins son ancienneté
        entry.insert(u"last_seen", nowUtc.addMSecs(peer.lastSeenMs - nowMs).toString(Qt::ISODateWithMs));
        entry.insert(u"received", qint64(peer.received));
        entry.insert(u"missed", qint64(peer.missed));
        entry.insert(u"rejected", qint64(peer.rejected));
        list.append(entry);
    }
    return list;
}
