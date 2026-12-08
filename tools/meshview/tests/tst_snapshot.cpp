#include "samples.h"
#include "snapshot.h"

#include <QJsonArray>
#include <QTest>

// Lecture d'un document de nœud, sur les documents réels et sur des cas limites
class TstSnapshot : public QObject
{
    Q_OBJECT

    static NodeSnapshot parse(const QJsonObject &doc)
    {
        QString error;
        const auto s = NodeSnapshot::fromJson(toBytes(doc), &error);
        if (!s)
            qFatal("document refusé : %s", qPrintable(error));
        return *s;
    }

private slots:
    void macToNode_data()
    {
        QTest::addColumn<QString>("mac");
        QTest::addColumn<int>("id");
        QTest::newRow("node-4 vers node-1") << QStringLiteral("02:00:00:00:04:01") << 4;
        QTest::newRow("hexadécimal") << QStringLiteral("02:00:00:00:0a:03") << 10;
        QTest::newRow("autre préfixe") << QStringLiteral("52:54:00:12:35:02") << 0;
        QTest::newRow("pas hexadécimal") << QStringLiteral("02:00:00:00:zz:01") << 0;
        QTest::newRow("vide") << QString() << 0;
    }

    void macToNode()
    {
        QFETCH(QString, mac);
        QFETCH(int, id);
        QCOMPARE(nodeIdFromMac(mac), id);
    }

    void allSamplesParse()
    {
        const QList<Sample> samples = loadSamples();
        QCOMPARE(samples.size(), 8);
        for (const Sample &s : samples) {
            const NodeSnapshot n = parse(s.doc);
            QVERIFY(n.id >= 1 && n.id <= 4);
            QCOMPARE(n.name, QStringLiteral("node-%1").arg(n.id));
            QVERIFY(n.meshdAvailable);
            QCOMPARE(n.peers.size(), 3);
            QCOMPARE(n.neighbors.size(), 2);        // node-5 éteint : 2 voisins chacun
            QCOMPARE(n.ports.size(), 8);
        }
    }

    void node1Details()
    {
        const NodeSnapshot n = parse(loadSamples().at(0).doc);
        QCOMPARE(n.id, 1);

        // Pairs : tous en ligne, avec une position
        for (const PeerView &p : n.peers) {
            QVERIFY(p.up);
            QVERIFY(p.hasPosition);
            QVERIFY(p.lat > 45.0 && p.lat < 45.1);
            QVERIFY(p.boot != 0);
            QVERIFY(p.lastSeen.isValid());
        }

        // Voisins directs : node-2 par eth1, node-4 par eth2
        QCOMPARE(n.neighbors.at(0).id, 2);
        QCOMPARE(n.neighbors.at(0).iface, QStringLiteral("eth1"));
        QCOMPARE(n.neighbors.at(1).id, 4);
        QCOMPARE(n.neighbors.at(1).iface, QStringLiteral("eth2"));
        QVERIFY(n.neighbors.at(0).tq > 200);

        // Ports : accès (un VLAN, PVID) et trunk (deux VLAN, sans PVID)
        const auto port = [&n](const QString &name) {
            for (const Port &p : n.ports)
                if (p.name == name)
                    return p;
            qFatal("port absent : %s", qPrintable(name));
        };
        QCOMPARE(port(QStringLiteral("vid-cam1")).vlans, QList<int>{20});
        QCOMPARE(port(QStringLiteral("vid-cam1")).pvid, 20);
        QCOMPARE(port(QStringLiteral("cmd-calc")).pvid, 10);
        QCOMPARE(port(QStringLiteral("trk-poste1")).vlans, (QList<int>{10, 20}));
        QCOMPARE(port(QStringLiteral("trk-poste1")).pvid, 0);
        QVERIFY(port(QStringLiteral("vid-cam1")).rxBytes > 1000000);   // la vidéo de cam1

        // Abonnements : poste1 et poste3 au flux de cam1, poste2 à celui de cam2
        QCOMPARE(n.subscriptions.size(), 3);
        QCOMPARE(n.subscriptions.at(0).group, QStringLiteral("239.1.1.1"));
        QCOMPARE(n.subscriptions.at(0).port, QStringLiteral("trk-poste1"));
        QCOMPARE(n.subscriptions.at(1).port, QStringLiteral("trk-poste3"));
        QCOMPARE(n.subscriptions.at(2).group, QStringLiteral("239.1.1.2"));
        QCOMPARE(n.subscriptions.at(2).vlan, 20);
    }

    void node2SeesSubscriptionsThroughTrunk()
    {
        const NodeSnapshot n = parse(loadSamples().at(1).doc);
        QCOMPARE(n.id, 2);
        QCOMPARE(n.subscriptions.size(), 2);
        for (const Subscription &s : n.subscriptions)
            QCOMPARE(s.port, QStringLiteral("bat0.20"));
    }

    void addressesAndInventory()
    {
        // Champs ajoutés à l'étape 6.7 : adresses de bat0 et inventaire des équipements
        QJsonObject doc = loadSamples().at(0).doc;
        doc.insert(u"addresses", QJsonArray{
            QJsonObject{{QStringLiteral("family"), QStringLiteral("inet")}, {QStringLiteral("local"), QStringLiteral("10.99.0.1")},
                        {QStringLiteral("prefixlen"), 24}, {QStringLiteral("scope"), QStringLiteral("global")}},
            QJsonObject{{QStringLiteral("family"), QStringLiteral("inet6")}},           // sans adresse : écartée
        });
        doc.insert(u"devices", QJsonArray{
            QJsonObject{{QStringLiteral("device"), QStringLiteral("poste1")}, {QStringLiteral("port"), QStringLiteral("trk-poste1")},
                        {QStringLiteral("addresses"), QJsonArray{QStringLiteral("10.10.1.11/16"), QStringLiteral("10.20.1.11/16")}}},
            QJsonObject{{QStringLiteral("device"), QStringLiteral("x")}, {QStringLiteral("port"), QStringLiteral("absent")},
                        {QStringLiteral("addresses"), QJsonArray{QStringLiteral("10.0.0.1/8")}}},       // port inconnu : ignoré
        });
        const NodeSnapshot n = parse(doc);
        QCOMPARE(n.addresses.size(), 1);
        QCOMPARE(n.addresses.first().local, QStringLiteral("10.99.0.1"));
        QCOMPARE(n.addresses.first().prefixLength, 24);
        for (const Port &p : n.ports) {
            if (p.name == u"trk-poste1")
                QCOMPARE(p.addresses, QStringList({QStringLiteral("10.10.1.11/16"), QStringLiteral("10.20.1.11/16")}));
            else
                QVERIFY2(p.addresses.isEmpty(), qPrintable(p.name));
        }
    }

    void oldDocumentWithoutAddresses()
    {
        // Les échantillons relevés avant l'étape 6.7 n'ont ni adresses ni inventaire
        const NodeSnapshot n = parse(loadSamples().at(0).doc);
        QVERIFY(n.addresses.isEmpty());
        for (const Port &p : n.ports)
            QVERIFY(p.addresses.isEmpty());
    }

    void rejects_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("vide") << QByteArray();
        QTest::newRow("pas du JSON") << QByteArray("Error: x");
        QTest::newRow("tableau") << QByteArray("[1]");
        QTest::newRow("autre version") << QByteArray("{\"v\":2,\"id\":1}");
        QTest::newRow("sans numéro") << QByteArray("{\"v\":1,\"id\":0,\"meshd\":null}");
    }

    void rejects()
    {
        QFETCH(QByteArray, json);
        QString error;
        QVERIFY(!NodeSnapshot::fromJson(json, &error));
        QVERIFY(!error.isEmpty());
    }

    void meshdMissing()
    {
        QString error;
        const auto s = NodeSnapshot::fromJson("{\"v\":1,\"id\":3,\"name\":\"node-3\",\"meshd\":null,"
                                               "\"originators\":[],\"vlans\":[],\"mdb\":[],\"ports\":[],\"tools_age_ms\":-1}", &error);
        QVERIFY(s);
        QVERIFY(!s->meshdAvailable);
        QVERIFY(s->peers.isEmpty());
        QCOMPARE(s->toolsAgeMs, -1);
    }

    void identityFromMeshd()
    {
        // mesh-statusd sans fichier d'identité : id 0, nom « inconnu » ; meshd les donne
        QString error;
        const auto s = NodeSnapshot::fromJson("{\"v\":1,\"id\":0,\"name\":\"inconnu\","
                                               "\"meshd\":{\"id\":4,\"name\":\"node-4\",\"peers\":[]}}", &error);
        QVERIFY(s);
        QCOMPARE(s->id, 4);
        QCOMPARE(s->name, QStringLiteral("node-4"));
    }
};

QTEST_GUILESS_MAIN(TstSnapshot)
#include "tst_snapshot.moc"
