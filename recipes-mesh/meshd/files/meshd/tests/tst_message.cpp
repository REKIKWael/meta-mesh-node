// Tests de Message : écriture puis relecture, messages invalides refusés
#include "message.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

class TstMessage : public QObject
{
    Q_OBJECT

private slots:
    void roundTrip();
    void limitsAccepted();
    void invalid_data();
    void invalid();
};

// Un message valable, point de départ des tests
static Message sample()
{
    return Message {
        .id = 3,
        .name = QStringLiteral("node-3"),
        .boot = 4000000000u,            // au-delà de 2^31 : vérifie qu'il n'y a pas de débordement
        .seq = 42,
        .uptime = 185,
        .interval = 2,
        .subnets = {QStringLiteral("10.3.0.0/16")},
        .lat = 45.031655,
        .lon = 4.998878,
    };
}

// Le message modifié par change(), en JSON compact
template <typename Change>
static QByteArray variant(Change change)
{
    QJsonObject o = sample().toJsonObject();
    change(o);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

// Écrit puis relu, le message doit être identique
void TstMessage::roundTrip()
{
    const Message m = sample();
    const std::optional<Message> back = Message::fromJson(m.toJson());
    QVERIFY(back);
    QCOMPARE(back->id, m.id);
    QCOMPARE(back->name, m.name);
    QCOMPARE(back->boot, m.boot);
    QCOMPARE(back->seq, m.seq);
    QCOMPARE(back->uptime, m.uptime);
    QCOMPARE(back->interval, m.interval);
    QCOMPARE(back->subnets, m.subnets);
    QCOMPARE(back->lat, m.lat);
    QCOMPARE(back->lon, m.lon);
}

// Les valeurs extrêmes autorisées doivent passer
void TstMessage::limitsAccepted()
{
    const QByteArray low = variant([](QJsonObject &o) {
        o[u"id"] = 1; o[u"boot"] = 0; o[u"seq"] = 1; o[u"uptime"] = 0; o[u"interval"] = 1;
        o[u"subnets"] = QJsonArray();
        o[u"pos"] = QJsonObject {{QStringLiteral("lat"), -90}, {QStringLiteral("lon"), -180}};
    });
    QVERIFY2(Message::fromJson(low), low.constData());

    const QByteArray high = variant([](QJsonObject &o) {
        o[u"id"] = 99; o[u"boot"] = qint64(4294967295); o[u"interval"] = 60;
        o[u"name"] = QString(32, u'x');
        o[u"subnets"] = QJsonArray {QStringLiteral("fd00::/8"), QStringLiteral("10.3.0.0/16")};
        o[u"pos"] = QJsonObject {{QStringLiteral("lat"), 90}, {QStringLiteral("lon"), 180}};
    });
    QVERIFY2(Message::fromJson(high), high.constData());
}

// Chaque ligne : un message à refuser
void TstMessage::invalid_data()
{
    QTest::addColumn<QByteArray>("data");

    QTest::newRow("pas du JSON") << QByteArray("bonjour");
    QTest::newRow("tableau JSON") << QByteArray("[1, 2, 3]");
    QTest::newRow("version 2") << variant([](QJsonObject &o) { o[u"v"] = 2; });
    QTest::newRow("sans version") << variant([](QJsonObject &o) { o.remove(u"v"); });
    QTest::newRow("id 0") << variant([](QJsonObject &o) { o[u"id"] = 0; });
    QTest::newRow("id 100") << variant([](QJsonObject &o) { o[u"id"] = 100; });
    QTest::newRow("id en texte") << variant([](QJsonObject &o) { o[u"id"] = QStringLiteral("3"); });
    QTest::newRow("nom vide") << variant([](QJsonObject &o) { o[u"name"] = QString(); });
    QTest::newRow("nom de 33 caractères") << variant([](QJsonObject &o) { o[u"name"] = QString(33, u'x'); });
    QTest::newRow("boot négatif") << variant([](QJsonObject &o) { o[u"boot"] = -1; });
    QTest::newRow("boot sur 33 bits") << variant([](QJsonObject &o) { o[u"boot"] = qint64(4294967296); });
    QTest::newRow("seq 0") << variant([](QJsonObject &o) { o[u"seq"] = 0; });
    QTest::newRow("seq à virgule") << variant([](QJsonObject &o) { o[u"seq"] = 1.5; });
    QTest::newRow("uptime négatif") << variant([](QJsonObject &o) { o[u"uptime"] = -1; });
    QTest::newRow("intervalle 0") << variant([](QJsonObject &o) { o[u"interval"] = 0; });
    QTest::newRow("intervalle 61") << variant([](QJsonObject &o) { o[u"interval"] = 61; });
    QTest::newRow("sans subnets") << variant([](QJsonObject &o) { o.remove(u"subnets"); });
    QTest::newRow("subnets pas en tableau") << variant([](QJsonObject &o) { o[u"subnets"] = QStringLiteral("10.3.0.0/16"); });
    QTest::newRow("sous-réseau faux") << variant([](QJsonObject &o) { o[u"subnets"] = QJsonArray {QStringLiteral("pas-un-réseau")}; });
    QTest::newRow("sous-réseau nombre") << variant([](QJsonObject &o) { o[u"subnets"] = QJsonArray {5}; });
    QTest::newRow("sans position") << variant([](QJsonObject &o) { o.remove(u"pos"); });
    QTest::newRow("latitude 91") << variant([](QJsonObject &o) {
        o[u"pos"] = QJsonObject {{QStringLiteral("lat"), 91}, {QStringLiteral("lon"), 5}}; });
    QTest::newRow("longitude -181") << variant([](QJsonObject &o) {
        o[u"pos"] = QJsonObject {{QStringLiteral("lat"), 45}, {QStringLiteral("lon"), -181}}; });
}

void TstMessage::invalid()
{
    QFETCH(QByteArray, data);
    QVERIFY2(!Message::fromJson(data), data.constData());
}

QTEST_GUILESS_MAIN(TstMessage)
#include "tst_message.moc"
