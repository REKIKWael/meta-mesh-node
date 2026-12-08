#include "document.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

// Assemblage du document envoyé à l'écran : forme, et repli sur null ou []
// quand une partie manque ou est mal formée
class TstDocument : public QObject
{
    Q_OBJECT

    static QJsonObject parse(const QByteArray &doc)
    {
        QJsonParseError error;
        const QJsonDocument json = QJsonDocument::fromJson(doc, &error);
        if (error.error != QJsonParseError::NoError || !json.isObject())
            qFatal("document invalide : %s", doc.constData());
        return json.object();
    }

    static ToolOutputs sample()
    {
        ToolOutputs t;
        t.originators = "[{\"orig_address\":\"02:00:00:00:02:03\",\"neigh_address\":\"02:00:00:00:02:01\",\"tq\":246,\"best\":true}]";
        t.bridge = "[{\"ifname\":\"br0\",\"vlans\":[{\"vlan\":10},{\"vlan\":20}]}]\n[{\"mdb\":[],\"router\":{}}]\n";
        t.ports = "[{\"ifname\":\"vid-cam1\",\"stats64\":{\"tx\":{\"packets\":12}}}]";
        t.addresses = "[{\"ifindex\":5,\"ifname\":\"bat0\",\"addr_info\":["
                      "{\"family\":\"inet\",\"local\":\"10.99.0.1\",\"prefixlen\":24,\"scope\":\"global\",\"valid_life_time\":4294967295},"
                      "{\"family\":\"inet6\",\"local\":\"fd5e:21a7:c03b::1\",\"prefixlen\":64,\"scope\":\"global\"},"
                      "{\"family\":\"inet6\",\"local\":\"fe80::ff:fe00:100\",\"prefixlen\":64,\"scope\":\"link\"}]}]";
        return t;
    }

    static constexpr char Inventory[] =
        "[{\"device\":\"cam1\",\"port\":\"vid-cam1\",\"addresses\":[\"10.20.1.1/16\"]},"
        "{\"device\":\"poste1\",\"port\":\"trk-poste1\",\"addresses\":[\"10.10.1.11/16\",\"10.20.1.11/16\"]}]";

private slots:
    void complete()
    {
        const QJsonObject d = parse(buildDocument(1, QStringLiteral("node-1"),
                                                  "{\"id\":1,\"name\":\"node-1\",\"peers\":[{\"id\":2}]}",
                                                  Inventory, sample(), 1200));
        QCOMPARE(d.value(u"v").toInt(), 1);
        QCOMPARE(d.value(u"id").toInt(), 1);
        QCOMPARE(d.value(u"name").toString(), QStringLiteral("node-1"));
        QCOMPARE(d.value(u"meshd").toObject().value(u"peers").toArray().size(), 1);
        QCOMPARE(d.value(u"originators").toArray().at(0).toObject().value(u"tq").toInt(), 246);
        QCOMPARE(d.value(u"vlans").toArray().at(0).toObject().value(u"ifname").toString(), QStringLiteral("br0"));
        QCOMPARE(d.value(u"mdb").toArray().size(), 1);
        QCOMPARE(d.value(u"ports").toArray().size(), 1);
        QCOMPARE(d.value(u"tools_age_ms").toInteger(), 1200);
    }

    void oneLineEndingWithNewline()
    {
        const QByteArray doc = buildDocument(1, QStringLiteral("node-1"), "{}", Inventory, sample(), 0);
        QVERIFY(doc.endsWith('\n'));
        QCOMPARE(doc.count('\n'), 1);
    }

    void fallbacks_data()
    {
        QTest::addColumn<QByteArray>("peers");
        QTest::addColumn<QByteArray>("text");
        QTest::newRow("vides") << QByteArray() << QByteArray();
        QTest::newRow("tronqués") << QByteArray("{\"id\":1,\"pee") << QByteArray("[{\"tq\":2");
        QTest::newRow("mauvais type") << QByteArray("[1,2]") << QByteArray("{\"a\":1}");
        QTest::newRow("message d'erreur") << QByteArray("rien") << QByteArray("Error: cannot find device");
    }

    void fallbacks()
    {
        QFETCH(QByteArray, peers);
        QFETCH(QByteArray, text);
        const ToolOutputs bad{text, text + '\n' + text, text, text};
        const QJsonObject d = parse(buildDocument(3, QStringLiteral("node-3"), peers, text, bad, -1));
        QVERIFY(d.value(u"meshd").isNull());
        for (const char16_t *key : {u"addresses", u"devices", u"originators", u"vlans", u"mdb", u"ports"}) {
            QVERIFY2(d.value(key).isArray(), qPrintable(QString::fromUtf16(key)));
            QCOMPARE(d.value(key).toArray().size(), 0);
        }
        QCOMPARE(d.value(u"tools_age_ms").toInteger(), -1);
        QCOMPARE(d.value(u"name").toString(), QStringLiteral("node-3"));
    }

    void bridgeWithoutMdbLine()
    {
        ToolOutputs t = sample();
        t.bridge = "[{\"ifname\":\"br0\",\"vlans\":[]}]";      // une seule ligne, sans fin de ligne
        const QJsonObject d = parse(buildDocument(1, QStringLiteral("node-1"), "{}", {}, t, 0));
        QCOMPARE(d.value(u"vlans").toArray().size(), 1);
        QCOMPARE(d.value(u"mdb").toArray().size(), 0);
    }

    void addresses()
    {
        const QJsonObject d = parse(buildDocument(1, QStringLiteral("node-1"), "{}", {}, sample(), 0));
        const QJsonArray a = d.value(u"addresses").toArray();
        QCOMPARE(a.size(), 3);
        QCOMPARE(a.at(0).toObject(), QJsonObject({{QStringLiteral("family"), QStringLiteral("inet")},
                                                  {QStringLiteral("local"), QStringLiteral("10.99.0.1")},
                                                  {QStringLiteral("prefixlen"), 24},
                                                  {QStringLiteral("scope"), QStringLiteral("global")}}));
        QCOMPARE(a.at(2).toObject().value(u"scope").toString(), QStringLiteral("link"));
    }

    void devicesInventory()
    {
        const QJsonObject d = parse(buildDocument(1, QStringLiteral("node-1"), "{}", Inventory, sample(), 0));
        const QJsonArray devices = d.value(u"devices").toArray();
        QCOMPARE(devices.size(), 2);
        const QJsonObject poste = devices.at(1).toObject();
        QCOMPARE(poste.value(u"device").toString(), QStringLiteral("poste1"));
        QCOMPARE(poste.value(u"port").toString(), QStringLiteral("trk-poste1"));
        QCOMPARE(poste.value(u"addresses").toArray(),
                 QJsonArray({QStringLiteral("10.10.1.11/16"), QStringLiteral("10.20.1.11/16")}));
    }

    void incompleteEntriesDropped()
    {
        // Équipement sans port, port sans équipement, adresse qui n'est pas une chaîne
        const QByteArray inventory =
            "[{\"device\":\"cam1\"},{\"port\":\"vid-cam2\"},"
            "{\"device\":\"calc\",\"port\":\"cmd-calc\",\"addresses\":[42,\"10.10.1.1/16\"]}]";
        ToolOutputs t = sample();
        t.addresses = "[{\"ifname\":\"bat0\",\"addr_info\":[{\"family\":\"inet\"},{\"local\":\"10.99.0.1\"}]}]";
        const QJsonObject d = parse(buildDocument(1, QStringLiteral("node-1"), "{}", inventory, t, 0));
        QCOMPARE(d.value(u"addresses").toArray().size(), 0);
        const QJsonArray devices = d.value(u"devices").toArray();
        QCOMPARE(devices.size(), 1);
        QCOMPARE(devices.at(0).toObject().value(u"addresses").toArray(),
                 QJsonArray({QStringLiteral("10.10.1.1/16")}));
    }

    void nameIsEscaped()
    {
        const QJsonObject d = parse(buildDocument(1, QStringLiteral("nœud \"1\""), "{}", {}, sample(), 0));
        QCOMPARE(d.value(u"name").toString(), QStringLiteral("nœud \"1\""));
    }
};

QTEST_GUILESS_MAIN(TstDocument)
#include "tst_document.moc"
