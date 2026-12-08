#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include "nodeclient.h"

// NodeClient face à un faux mesh-statusd local : document reçu, connexion
// refusée, fermée sans données, et nœud muet jusqu'au délai
class TestNodeClient : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        // Ni le délai ni la fermeture ne doivent lire un socket fermé
        QTest::failOnWarning(QRegularExpression(QStringLiteral("device not open")));
    }

    void documentReceived()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&server] {
            QTcpSocket *peer = server.nextPendingConnection();
            peer->write("{\"v\":1}");
            peer->disconnectFromHost();
        });

        NodeClient client(3, QStringLiteral("127.0.0.1"), server.serverPort());
        QSignalSpy received(&client, &NodeClient::received);
        QSignalSpy failed(&client, &NodeClient::failed);
        client.poll();
        QVERIFY(received.wait(5000));
        QCOMPARE(received.first().at(0).toInt(), 3);
        QCOMPARE(received.first().at(1).toByteArray(), QByteArray("{\"v\":1}"));
        QCOMPARE(failed.count(), 0);
    }

    void refused()
    {
        quint16 port = 0;
        {
            QTcpServer probe;                       // un port libre, puis refermé
            QVERIFY(probe.listen(QHostAddress::LocalHost));
            port = probe.serverPort();
        }
        NodeClient client(1, QStringLiteral("127.0.0.1"), port);
        QSignalSpy failed(&client, &NodeClient::failed);
        client.poll();
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().at(1).toString().contains(QStringLiteral("refused")));
    }

    void closedWithoutData()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&server] {
            server.nextPendingConnection()->disconnectFromHost();
        });
        NodeClient client(2, QStringLiteral("127.0.0.1"), server.serverPort());
        QSignalSpy failed(&client, &NodeClient::failed);
        client.poll();
        QVERIFY(failed.wait(5000));
        QCOMPARE(failed.first().at(1).toString(), QStringLiteral("connexion fermée sans données"));
    }

    void silentNodeTimesOut()
    {
        // Le faux nœud accepte la connexion et ne répond jamais
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        NodeClient client(4, QStringLiteral("127.0.0.1"), server.serverPort(), nullptr, 300);
        QSignalSpy received(&client, &NodeClient::received);
        QSignalSpy failed(&client, &NodeClient::failed);
        client.poll();
        QVERIFY(failed.wait(5000));
        QCOMPARE(failed.first().at(1).toString(), QStringLiteral("pas de réponse en 0.3 s"));
        QCOMPARE(failed.count(), 1);                // un seul échec, pas de second appel
        QCOMPARE(received.count(), 0);

        // La demande suivante repart normalement
        client.poll();
        QVERIFY(failed.wait(5000));
        QCOMPARE(failed.count(), 2);
    }
};

QTEST_MAIN(TestNodeClient)
#include "tst_nodeclient.moc"
