#include "meshstate.h"
#include "samples.h"

#include <QJsonArray>
#include <functional>
#include <QTest>

// Fusion des documents : états, liens, débits et alertes. Temps simulé.
class TstMeshState : public QObject
{
    Q_OBJECT

    const QDateTime t0 = QDateTime(QDate(2026, 12, 4), QTime(8, 0));

    static NodeSnapshot parse(const QJsonObject &doc)
    {
        QString error;
        const auto s = NodeSnapshot::fromJson(toBytes(doc), &error);
        if (!s)
            qFatal("document refusé : %s", qPrintable(error));
        return *s;
    }

    // Premier tour des échantillons : les 4 nœuds, à 1 s d'écart
    MeshState firstRound()
    {
        MeshState state;
        const QList<Sample> samples = loadSamples();
        for (int i = 0; i < 4; ++i)
            state.update(parse(samples.at(i).doc), 1000 * i, t0.addSecs(i));
        return state;
    }

    // Document d'un nœud du premier tour, avec l'état d'un pair modifié
    static NodeSnapshot withPeer(int observer, int peer, const QString &state, qint64 boot = -1)
    {
        QJsonObject doc = loadSamples().at(observer - 1).doc;
        QJsonObject meshd = doc.value(u"meshd").toObject();
        QJsonArray peers = meshd.value(u"peers").toArray();
        for (qsizetype i = 0; i < peers.size(); ++i) {
            QJsonObject p = peers.at(i).toObject();
            if (p.value(u"id").toInt() != peer)
                continue;
            p.insert(u"state", state);
            if (boot >= 0)
                p.insert(u"boot", boot);
            peers.replace(i, p);
        }
        meshd.insert(u"peers", peers);
        doc.insert(u"meshd", meshd);
        return parse(doc);
    }

    // Document d'un nœud du premier tour, avec une table des pairs modifiée
    static NodeSnapshot withPeers(int observer, const std::function<void(QJsonArray &)> &change)
    {
        QJsonObject doc = loadSamples().at(observer - 1).doc;
        QJsonObject meshd = doc.value(u"meshd").toObject();
        QJsonArray peers = meshd.value(u"peers").toArray();
        change(peers);
        meshd.insert(u"peers", peers);
        doc.insert(u"meshd", meshd);
        return parse(doc);
    }

    // Ajoute node-5, copié sur le premier pair de la table
    static void addNode5(QJsonArray &peers)
    {
        QJsonObject p = peers.first().toObject();
        p.insert(u"id", 5);
        p.insert(u"name", QStringLiteral("node-5"));
        p.insert(u"boot", 12345);
        p.insert(u"state", QStringLiteral("up"));
        peers.append(p);
    }

private slots:
    void firstRoundGivesStateWithoutAlerts()
    {
        const MeshState state = firstRound();
        QVERIFY(state.alerts().isEmpty());

        const QList<NodeStatus> nodes = state.nodes(4000);
        QCOMPARE(nodes.size(), 4);
        for (const NodeStatus &n : nodes) {
            QCOMPARE(n.mesh, NodeStatus::Mesh::Up);
            QCOMPARE(n.seenUpBy.size(), 3);
            QVERIFY(n.seenLostBy.isEmpty());
            QVERIFY(n.reachable);
            QVERIFY(n.hasPosition);
            QVERIFY(n.uptime > 0);
        }
        QCOMPARE(nodes.at(0).name, QStringLiteral("node-1"));
        QCOMPARE(nodes.at(0).dataAgeMs, 4000);
        QCOMPARE(nodes.at(3).dataAgeMs, 1000);
    }

    void linksFollowTopology()
    {
        // Topologie du banc : 1-2, 2-3, 3-4, 4-1 (node-5 éteint)
        const QList<Link> links = firstRound().links(4000);
        QCOMPARE(links.size(), 4);
        const QList<std::pair<int, int>> expected{{1, 2}, {1, 4}, {2, 3}, {3, 4}};
        for (qsizetype i = 0; i < links.size(); ++i) {
            QCOMPARE(std::pair(links.at(i).a, links.at(i).b), expected.at(i));
            QVERIFY(links.at(i).tqAB > 0);              // les deux sens sont connus
            QVERIFY(links.at(i).tqBA > 0);
        }
    }

    void portRoles()
    {
        const QList<PortStatus> ports = firstRound().ports(1);
        QCOMPARE(ports.size(), 8);
        QHash<QString, PortStatus> byName;
        for (const PortStatus &p : ports)
            byName.insert(p.port.name, p);
        QCOMPARE(byName.value(QStringLiteral("cmd-calc")).role, QStringLiteral("commande"));
        QCOMPARE(byName.value(QStringLiteral("cmd-calc")).device, QStringLiteral("calc"));
        QCOMPARE(byName.value(QStringLiteral("vid-cam2")).role, QStringLiteral("vidéo"));
        QCOMPARE(byName.value(QStringLiteral("trk-poste3")).role, QStringLiteral("trunk"));
        QCOMPARE(byName.value(QStringLiteral("bat0.20")).role, QStringLiteral("maillage"));
        QCOMPARE(byName.value(QStringLiteral("bat0.20")).device, QStringLiteral("VLAN 20 du maillage"));
        QCOMPARE(byName.value(QStringLiteral("vid-cam1")).rxRate, -1.0);      // un seul relevé
        QCOMPARE(firstRound().subscriptions(1).size(), 3);
        QVERIFY(firstRound().ports(9).isEmpty());
    }

    void ratesFromTwoReadings()
    {
        MeshState state;
        QJsonObject doc = loadSamples().at(0).doc;
        doc.insert(u"tools_age_ms", 0);
        state.update(parse(doc), 10000, t0);

        // 5 s plus tard, des outils relancés : +625 000 octets reçus de cam1 (1 Mbit/s)
        QJsonArray ports = doc.value(u"ports").toArray();
        for (qsizetype i = 0; i < ports.size(); ++i) {
            QJsonObject p = ports.at(i).toObject();
            if (p.value(u"ifname").toString() != u"vid-cam1")
                continue;
            QJsonObject stats = p.value(u"stats64").toObject();
            QJsonObject rx = stats.value(u"rx").toObject();
            rx.insert(u"bytes", rx.value(u"bytes").toInteger() + 625000);
            stats.insert(u"rx", rx);
            p.insert(u"stats64", stats);
            ports.replace(i, p);
        }
        doc.insert(u"ports", ports);
        doc.insert(u"tools_age_ms", 1000);              // relevé fait 1 s avant la réception
        state.update(parse(doc), 16000, t0.addSecs(6));

        for (const PortStatus &p : state.ports(1)) {
            if (p.port.name == u"vid-cam1")
                QCOMPARE(p.rxRate, 125000.0);           // 625 000 octets en 5 s
            else
                QCOMPARE(p.rxRate, 0.0);
        }
    }

    void sameToolOutputKeepsRates()
    {
        // Le démon renvoie les mêmes sorties (moins de 5 s) : pas de nouveau débit
        MeshState state;
        QJsonObject doc = loadSamples().at(0).doc;
        doc.insert(u"tools_age_ms", 0);
        state.update(parse(doc), 10000, t0);
        doc.insert(u"tools_age_ms", 2000);
        state.update(parse(doc), 12000, t0.addSecs(2));
        for (const PortStatus &p : state.ports(1))
            QCOMPARE(p.rxRate, -1.0);
    }

    void lostSeenByTwoNodesGivesOneAlert()
    {
        MeshState state = firstRound();
        state.update(withPeer(2, 3, QStringLiteral("lost")), 5000, t0.addSecs(5));
        state.update(withPeer(4, 3, QStringLiteral("lost")), 6000, t0.addSecs(6));

        QCOMPARE(state.alerts().size(), 1);
        const Alert &a = state.alerts().first();
        QCOMPARE(a.kind, Alert::Kind::Lost);
        QCOMPARE(a.level, Alert::Level::Critical);
        QCOMPARE(a.subject, 3);
        QCOMPARE(a.text, QStringLiteral("node-3 est perdu : plus aucun message"));
        QCOMPARE(a.observers, (QStringList{QStringLiteral("node-2"), QStringLiteral("node-4")}));
        QCOMPARE(a.time, t0.addSecs(5));

        // node-1 le voit encore en ligne : état « en ligne », mais perdu pour deux nœuds
        NodeStatus n3;
        for (const NodeStatus &n : state.nodes(6000))
            if (n.id == 3)
                n3 = n;
        QCOMPARE(n3.mesh, NodeStatus::Mesh::Up);
        QCOMPARE(n3.seenUpBy, QStringList{QStringLiteral("node-1")});
        QCOMPARE(n3.seenLostBy, (QStringList{QStringLiteral("node-2"), QStringLiteral("node-4")}));
    }

    void lostEverywhere()
    {
        MeshState state = firstRound();
        for (const int observer : {1, 2, 4})
            state.update(withPeer(observer, 3, QStringLiteral("lost")), 5000, t0.addSecs(5));
        for (const NodeStatus &n : state.nodes(6000)) {
            if (n.id == 3)
                QCOMPARE(n.mesh, NodeStatus::Mesh::Lost);
        }
    }

    void returnWithNewBoot()
    {
        MeshState state = firstRound();
        state.update(withPeer(1, 3, QStringLiteral("lost")), 5000, t0.addSecs(5));
        state.update(withPeer(1, 3, QStringLiteral("up"), 42), 9000, t0.addSecs(9));

        // La plus récente en premier : redémarrage, retour, puis perte
        QCOMPARE(state.alerts().size(), 3);
        QCOMPARE(state.alerts().at(0).kind, Alert::Kind::Restarted);
        QCOMPARE(state.alerts().at(0).text, QStringLiteral("node-3 a redémarré"));
        QCOMPARE(state.alerts().at(1).kind, Alert::Kind::Joined);
        QCOMPARE(state.alerts().at(1).text, QStringLiteral("node-3 a rejoint le maillage"));
        QCOMPARE(state.alerts().at(2).kind, Alert::Kind::Lost);
    }

    void sameEventLaterIsNewAlert()
    {
        MeshState state = firstRound();
        state.update(withPeer(1, 3, QStringLiteral("lost")), 5000, t0);
        state.update(withPeer(1, 3, QStringLiteral("up")), 6000, t0);
        state.update(withPeer(1, 3, QStringLiteral("lost")), 5000 + MeshState::GroupWindowMs + 1000, t0);
        int lost = 0;
        for (const Alert &a : state.alerts())
            lost += a.kind == Alert::Kind::Lost;
        QCOMPARE(lost, 2);
    }

    void screenReachability()
    {
        MeshState state = firstRound();
        state.markUnreachable(4, QStringLiteral("Connection refused"), 5000, t0.addSecs(5));
        state.markUnreachable(4, QStringLiteral("Connection refused"), 7000, t0.addSecs(7));   // pas de 2e alerte
        QCOMPARE(state.alerts().size(), 1);
        QCOMPARE(state.alerts().first().kind, Alert::Kind::Unreachable);
        QCOMPARE(state.alerts().first().text,
                 QStringLiteral("node-4 ne répond plus à l'écran (Connection refused)"));
        QCOMPARE(state.alerts().first().observers, QStringList{QStringLiteral("écran")});

        for (const NodeStatus &n : state.nodes(7000)) {
            if (n.id == 4) {
                QVERIFY(!n.reachable);
                QCOMPARE(n.screenError, QStringLiteral("Connection refused"));
                QCOMPARE(n.mesh, NodeStatus::Mesh::Up);     // les autres le voient toujours
            }
        }

        state.update(parse(loadSamples().at(3).doc), 9000, t0.addSecs(9));
        QCOMPARE(state.alerts().size(), 2);
        QCOMPARE(state.alerts().first().kind, Alert::Kind::Reachable);
    }

    void neverReachedNodeGivesNoAlert()
    {
        MeshState state = firstRound();
        state.markUnreachable(5, QStringLiteral("Connection refused"), 5000, t0);
        QVERIFY(state.alerts().isEmpty());
        QCOMPARE(state.nodes(5000).size(), 4);          // node-5 : personne n'en parle
    }

    void staleDocumentIsUnreachable()
    {
        MeshState state = firstRound();
        state.setReachableWindowMs(15000);
        // À 15,5 s : seul le document de node-1 (reçu à 0 s) a plus de 15 s
        for (const NodeStatus &n : state.nodes(15500))
            QCOMPARE(n.reachable, n.id != 1);
    }

    void unreachableNodeIsNoLongerAWitness()
    {
        // node-3 ne répond plus : ce que disait son dernier document ne compte plus
        MeshState state = firstRound();
        state.markUnreachable(3, QStringLiteral("connexion fermée sans données"), 5000, t0.addSecs(5));
        for (const NodeStatus &n : state.nodes(5000)) {
            QVERIFY(!n.seenUpBy.contains(QStringLiteral("node-3")));
            if (n.id != 3)
                QCOMPARE(n.seenUpBy.size(), 2);
        }
        // Ses liens ne sont plus connus que par ses voisins (2 et 4)
        for (const Link &l : state.links(5000)) {
            if (l.b == 3)
                QCOMPARE(l.tqBA, -1);           // 2-3 : sens vu par node-3 inconnu
            if (l.a == 3)
                QCOMPARE(l.tqAB, -1);           // 3-4
        }
        // Document trop vieux, même sans échec de connexion : pareil
        QCOMPARE(state.links(100000).size(), 0);
    }

    void acknowledgement()
    {
        MeshState state = firstRound();
        state.update(withPeer(1, 3, QStringLiteral("lost")), 5000, t0.addSecs(5));
        QVERIFY(!state.alerts().first().acknowledged);
        QCOMPARE(state.acknowledgeAll(), 1);
        QCOMPARE(state.acknowledgeAll(), 0);            // déjà acquittée
        QVERIFY(state.alerts().first().acknowledged);

        // Un nouveau témoin de la même perte ne la fait pas revenir
        state.update(withPeer(2, 3, QStringLiteral("lost")), 6000, t0.addSecs(6));
        QCOMPARE(state.alerts().size(), 1);
        QVERIFY(state.alerts().first().acknowledged);
        QCOMPARE(state.alerts().first().observers.size(), 2);

        // Une nouvelle alerte arrive non acquittée
        state.update(withPeer(1, 3, QStringLiteral("up")), 7000, t0.addSecs(7));
        QCOMPARE(state.alerts().size(), 2);
        QVERIFY(!state.alerts().first().acknowledged);
        QVERIFY(state.alerts().last().acknowledged);
    }

    void observerRestartIsNotAJoin()
    {
        // meshd redémarre sur node-3 : sa table repart vide, puis se remplit.
        // Les autres nœuds n'ont jamais quitté le maillage : aucune alerte.
        MeshState state = firstRound();
        state.update(withPeers(3, [](QJsonArray &peers) { peers = QJsonArray(); }), 5000, t0.addSecs(5));
        state.update(parse(loadSamples().at(2).doc), 7000, t0.addSecs(7));
        QVERIFY(state.alerts().isEmpty());
    }

    void newNodeJoins()
    {
        // node-5 arrive : vu d'abord par node-1, puis par node-2 : une seule alerte
        MeshState state = firstRound();
        state.update(withPeers(1, addNode5), 5000, t0.addSecs(5));
        QCOMPARE(state.alerts().size(), 1);
        QCOMPARE(state.alerts().first().kind, Alert::Kind::Joined);
        QCOMPARE(state.alerts().first().subject, 5);
        state.update(withPeers(2, addNode5), 6000, t0.addSecs(6));
        QCOMPARE(state.alerts().size(), 1);
        QCOMPARE(state.alerts().first().observers,
                 QStringList({QStringLiteral("node-1"), QStringLiteral("node-2")}));
    }

    void alertsAreCapped()
    {
        MeshState state = firstRound();
        for (int i = 0; i < MeshState::MaxAlerts + 20; ++i) {
            const qint64 t = 10000 + i * (MeshState::GroupWindowMs + 1);
            state.update(withPeer(1, 2, (i % 2) ? QStringLiteral("up") : QStringLiteral("lost")), t, t0);
        }
        QCOMPARE(state.alerts().size(), MeshState::MaxAlerts);
    }
};

QTEST_GUILESS_MAIN(TstMeshState)
#include "tst_meshstate.moc"
