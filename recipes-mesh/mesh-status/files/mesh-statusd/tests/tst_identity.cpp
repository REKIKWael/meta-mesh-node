#include "identity.h"

#include <QTest>

// Lecture de /run/node-identity/env, avec repli sur id 0 et « inconnu »
class TstIdentity : public QObject
{
    Q_OBJECT
private slots:
    void parse_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<int>("id");
        QTest::addColumn<QString>("name");
        QTest::newRow("normal") << QByteArray("NODE_ID=4\nNODE_NAME=node-4\n") << 4 << QStringLiteral("node-4");
        QTest::newRow("espaces, sans fin de ligne") << QByteArray("  NODE_NAME=node-12 \nNODE_ID=12") << 12 << QStringLiteral("node-12");
        QTest::newRow("vide") << QByteArray() << 0 << QStringLiteral("inconnu");
        QTest::newRow("id hors limites") << QByteArray("NODE_ID=100\nNODE_NAME=x\n") << 0 << QStringLiteral("x");
        QTest::newRow("id non numérique") << QByteArray("NODE_ID=abc\n") << 0 << QStringLiteral("inconnu");
        QTest::newRow("nom vide") << QByteArray("NODE_ID=2\nNODE_NAME=\n") << 2 << QStringLiteral("inconnu");
    }

    void parse()
    {
        QFETCH(QByteArray, text);
        QFETCH(int, id);
        QFETCH(QString, name);
        const Identity identity = Identity::fromEnvText(text);
        QCOMPARE(identity.id, id);
        QCOMPARE(identity.name, name);
    }

    void missingFile()
    {
        const Identity identity = Identity::load(QStringLiteral("/nonexistent/env"));
        QCOMPARE(identity.id, 0);
        QCOMPARE(identity.name, QStringLiteral("inconnu"));
    }
};

QTEST_GUILESS_MAIN(TstIdentity)
#include "tst_identity.moc"
