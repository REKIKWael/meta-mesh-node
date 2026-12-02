// Tests de PeerTable : arrivée, doublons, messages anciens, redémarrage, perte.
// Le temps est simulé : nowMs est passé à chaque appel, aucun test n'attend.
#include "peertable.h"

#include <QSignalSpy>
#include <QTest>

using Update = PeerTable::Update;

class TstPeerTable : public QObject
{
    Q_OBJECT

private slots:
    void firstMessageJoins();
    void sequenceGapCountsMissed();
    void duplicateRejected();
    void oldMessageRejected();
    void restartDetected();
    void lateMessageFromPreviousBootRejected();
    void lostAfterThreeAndHalfPeriods();
    void lostPeerReturns();
    void lostPeerReturnsAfterRestart();
    void duplicateDoesNotRevive();
    void timeoutUsesSenderInterval();
    void exportToJson();
};

static const QHostAddress From{QStringLiteral("fe80::ff:fe00:200%bat0")};

// Message du nœud <id>, démarrage <boot>, numéro <seq>, période de 2 s
static Message msg(int id, quint32 boot, quint64 seq, int interval = 2)
{
    return Message {
        .id = id,
        .name = QStringLiteral("node-%1").arg(id),
        .boot = boot,
        .seq = seq,
        .uptime = 100,
        .interval = interval,
        .subnets = {QStringLiteral("10.%1.0.0/16").arg(id)},
        .lat = 45.02,
        .lon = 5.0,
    };
}

void TstPeerTable::firstMessageJoins()
{
    PeerTable table;
    QSignalSpy joined(&table, &PeerTable::peerJoined);
    QSignalSpy changed(&table, &PeerTable::changed);

    QCOMPARE(table.update(msg(2, 7, 10), From, 0), Update::Joined);
    QCOMPARE(joined.count(), 1);
    QCOMPARE(changed.count(), 1);
    const Peer &peer = table.peers().value(2);
    QVERIFY(peer.up);
    QCOMPARE(peer.last.seq, quint64(10));
    QCOMPARE(peer.address, From);
    QCOMPARE(peer.received, quint64(1));
    QCOMPARE(peer.missed, quint64(0));     // on arrive en cours de route : pas un trou
}

void TstPeerTable::sequenceGapCountsMissed()
{
    PeerTable table;
    table.update(msg(2, 7, 10), From, 0);
    QCOMPARE(table.update(msg(2, 7, 11), From, 2000), Update::Accepted);
    QCOMPARE(table.update(msg(2, 7, 14), From, 8000), Update::Accepted);   // 12 et 13 perdus
    QCOMPARE(table.peers().value(2).missed, quint64(2));
    QCOMPARE(table.peers().value(2).received, quint64(3));
}

void TstPeerTable::duplicateRejected()
{
    PeerTable table;
    table.update(msg(2, 7, 10), From, 0);
    QSignalSpy changed(&table, &PeerTable::changed);

    QCOMPARE(table.update(msg(2, 7, 10), From, 100), Update::Duplicate);
    QCOMPARE(changed.count(), 0);                       // la table n'a pas changé
    QCOMPARE(table.peers().value(2).rejected, quint64(1));
    QCOMPARE(table.peers().value(2).lastSeenMs, qint64(0)); // un doublon ne compte pas comme signe de vie
}

void TstPeerTable::oldMessageRejected()
{
    PeerTable table;
    table.update(msg(2, 7, 10), From, 0);
    QCOMPARE(table.update(msg(2, 7, 9), From, 100), Update::Old);
    QCOMPARE(table.peers().value(2).last.seq, quint64(10));
    QCOMPARE(table.peers().value(2).rejected, quint64(1));
}

void TstPeerTable::restartDetected()
{
    PeerTable table;
    table.update(msg(2, 7, 50), From, 0);
    QSignalSpy restarted(&table, &PeerTable::peerRestarted);
    QSignalSpy joined(&table, &PeerTable::peerJoined);

    // Nouveau démarrage : la séquence repart de 1 et doit être acceptée
    QCOMPARE(table.update(msg(2, 8, 1), From, 2000), Update::Restarted);
    QCOMPARE(restarted.count(), 1);
    QCOMPARE(joined.count(), 0);                        // il n'avait pas été perdu
    QCOMPARE(table.update(msg(2, 8, 2), From, 4000), Update::Accepted);
    QCOMPARE(table.peers().value(2).missed, quint64(0));
}

void TstPeerTable::lateMessageFromPreviousBootRejected()
{
    PeerTable table;
    table.update(msg(2, 7, 50), From, 0);
    table.update(msg(2, 8, 1), From, 2000);
    // Un message de l'ancien démarrage arrive en retard : il ne doit pas
    // passer pour un nouveau redémarrage
    QCOMPARE(table.update(msg(2, 7, 51), From, 2100), Update::Old);
    QCOMPARE(table.peers().value(2).last.boot, quint32(8));
}

void TstPeerTable::lostAfterThreeAndHalfPeriods()
{
    PeerTable table;
    table.update(msg(2, 7, 10), From, 1000);
    QSignalSpy lost(&table, &PeerTable::peerLost);

    QCOMPARE(PeerTable::lostAfterMs(table.peers().value(2)), qint64(7000));
    table.expire(8000);                 // 7 s pile après le dernier message : encore là
    QCOMPARE(lost.count(), 0);
    table.expire(8001);                 // 1 ms de plus : perdu
    QCOMPARE(lost.count(), 1);
    QVERIFY(!table.peers().value(2).up);
    table.expire(20000);                // déjà perdu : pas de second signal
    QCOMPARE(lost.count(), 1);
}

void TstPeerTable::lostPeerReturns()
{
    PeerTable table;
    table.update(msg(2, 7, 10), From, 0);
    table.expire(10000);
    QSignalSpy joined(&table, &PeerTable::peerJoined);

    // Même démarrage, messages perdus entre-temps (coupure du lien par exemple)
    QCOMPARE(table.update(msg(2, 7, 16), From, 12000), Update::Joined);
    QCOMPARE(joined.count(), 1);
    QVERIFY(table.peers().value(2).up);
    QCOMPARE(table.peers().value(2).missed, quint64(5));
}

void TstPeerTable::lostPeerReturnsAfterRestart()
{
    PeerTable table;
    table.update(msg(2, 7, 10), From, 0);
    table.expire(10000);
    QSignalSpy joined(&table, &PeerTable::peerJoined);
    QSignalSpy restarted(&table, &PeerTable::peerRestarted);

    // Nœud arrêté puis relancé : il revient (rejoint), sans « redémarré » en plus
    QCOMPARE(table.update(msg(2, 8, 1), From, 30000), Update::Joined);
    QCOMPARE(joined.count(), 1);
    QCOMPARE(restarted.count(), 0);
}

void TstPeerTable::duplicateDoesNotRevive()
{
    PeerTable table;
    table.update(msg(2, 7, 10), From, 0);
    table.expire(10000);
    // Un vieux message rejoué ne doit pas faire revenir un pair perdu
    QCOMPARE(table.update(msg(2, 7, 10), From, 11000), Update::Duplicate);
    QVERIFY(!table.peers().value(2).up);
}

void TstPeerTable::timeoutUsesSenderInterval()
{
    PeerTable table;
    table.update(msg(2, 7, 1, 2), From, 0);     // période de 2 s : perdu après 7 s
    table.update(msg(3, 9, 1, 10), From, 0);    // période de 10 s : perdu après 35 s
    table.expire(7001);
    QVERIFY(!table.peers().value(2).up);
    QVERIFY(table.peers().value(3).up);
    table.expire(35001);
    QVERIFY(!table.peers().value(3).up);
}

void TstPeerTable::exportToJson()
{
    PeerTable table;
    table.update(msg(3, 9, 1), From, 0);
    table.update(msg(2, 7, 10), From, 3000);
    table.update(msg(2, 7, 10), From, 3500);    // doublon
    table.expire(8000);                         // node-3 perdu, node-2 encore là

    const QDateTime now = QDateTime::fromString(QStringLiteral("2026-12-02T21:00:10.000Z"), Qt::ISODateWithMs);
    const QJsonArray peers = table.toJson(10000, now);
    QCOMPARE(peers.size(), 2);

    const QJsonObject p2 = peers.at(0).toObject();      // rangés par identifiant
    QCOMPARE(p2.value(u"name").toString(), QStringLiteral("node-2"));
    QCOMPARE(p2.value(u"state").toString(), QStringLiteral("up"));
    QCOMPARE(p2.value(u"address").toString(), QStringLiteral("fe80::ff:fe00:200%bat0"));
    QCOMPARE(p2.value(u"last_seen").toString(), QStringLiteral("2026-12-02T21:00:03.000Z"));
    QCOMPARE(p2.value(u"rejected").toInteger(), qint64(1));
    QVERIFY(!p2.contains(u"v"));                        // version du format : pas dans l'export

    const QJsonObject p3 = peers.at(1).toObject();
    QCOMPARE(p3.value(u"name").toString(), QStringLiteral("node-3"));
    QCOMPARE(p3.value(u"state").toString(), QStringLiteral("lost"));
}

QTEST_GUILESS_MAIN(TstPeerTable)
#include "tst_peertable.moc"
