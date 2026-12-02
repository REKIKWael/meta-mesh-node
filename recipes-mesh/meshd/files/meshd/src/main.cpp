// meshd : démon du nœud de maillage (étape 4).
// Version 0.4 : configuration (/etc/meshd.conf), arrêt propre sur SIGTERM ou SIGINT,
// messages de vie en UDP multicast IPv6 sur l'interface du maillage,
// table des pairs exportée dans /run/meshd/peers.json.

#include "config.h"
#include "heartbeat.h"
#include "identity.h"
#include "peertable.h"
#include "signalwatcher.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTimer>
#include <QtGlobal>

#include <csignal>

// Garde-fou : refuse de compiler si le compilateur n'est pas en C++20
static_assert(__cplusplus >= 202002L, "meshd se compile en C++20");

int main(int argc, char *argv[])
{
    // En tout premier : SIGTERM et SIGINT seront lus par SignalWatcher
    if (!SignalWatcher::blockTerminationSignals()) {
        qCritical("impossible de bloquer SIGTERM et SIGINT");
        return 1;
    }

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meshd"));
    QCoreApplication::setApplicationVersion(QStringLiteral(MESHD_VERSION));

    // Options : --help, --version, --config, --identity et --state
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Démon du nœud de maillage"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption configOption(
        {QStringLiteral("c"), QStringLiteral("config")},
        QStringLiteral("Fichier de configuration (par défaut : /etc/meshd.conf)."),
        QStringLiteral("fichier"), QStringLiteral("/etc/meshd.conf"));
    const QCommandLineOption identityOption(
        {QStringLiteral("i"), QStringLiteral("identity")},
        QStringLiteral("Identité du nœud (par défaut : /run/node-identity/env)."),
        QStringLiteral("fichier"), QStringLiteral("/run/node-identity/env"));
    const QCommandLineOption stateOption(
        {QStringLiteral("s"), QStringLiteral("state")},
        QStringLiteral("État exporté (par défaut : /run/meshd/peers.json)."),
        QStringLiteral("fichier"), QStringLiteral("/run/meshd/peers.json"));
    parser.addOption(configOption);
    parser.addOption(identityOption);
    parser.addOption(stateOption);
    parser.process(app);

    Config config;
    QString error;
    if (!config.load(parser.value(configOption), &error)) {
        qCritical().noquote() << "configuration invalide :" << error;
        return 1;
    }

    Identity identity;
    if (!identity.load(parser.value(identityOption), &error)) {
        qCritical().noquote() << "identité du nœud inconnue :" << error;
        return 1;
    }

    SignalWatcher signalWatcher;
    if (!signalWatcher.isValid()) {
        qCritical("signalfd indisponible");
        return 1;
    }
    QObject::connect(&signalWatcher, &SignalWatcher::terminationRequested,
                     &app, [](int signalNumber) {
        qInfo("arrêt demandé (%s)", signalNumber == SIGTERM ? "SIGTERM" : "SIGINT");
        QCoreApplication::quit();       // sort de app.exec() ci-dessous
    });

    qInfo().noquote().nospace()
        << "meshd " << MESHD_VERSION << " démarré sur " << identity.name
        << " : interface " << config.interface << ", port " << config.port
        << ", un message toutes les " << config.intervalMs / 1000 << " s";

    // Horloge monotone : ne recule jamais, même si l'heure du système change
    QElapsedTimer clock;
    clock.start();

    Heartbeat heartbeat(config, identity);
    PeerTable peers;

    // Chaque message reçu va dans la table des pairs
    QObject::connect(&heartbeat, &Heartbeat::messageReceived, &peers,
                     [&](const Message &msg, const QHostAddress &from) {
        peers.update(msg, from, clock.elapsed());
    });

    // Événements de la table, écrits dans le journal
    QObject::connect(&peers, &PeerTable::peerJoined, [](const Peer &peer) {
        qInfo().noquote().nospace() << peer.last.name << " rejoint le maillage ("
                                    << peer.address.toString() << ")";
    });
    QObject::connect(&peers, &PeerTable::peerLost, [](const Peer &peer) {
        qInfo().noquote().nospace() << peer.last.name << " perdu : "
                                    << PeerTable::MissedMessages << " messages manqués";
    });
    QObject::connect(&peers, &PeerTable::peerRestarted, [](const Peer &peer) {
        qInfo().noquote().nospace() << peer.last.name << " a redémarré (uptime "
                                    << peer.last.uptime << " s)";
    });

    // Recherche des pairs silencieux deux fois par seconde
    QTimer expiryTimer;
    expiryTimer.setInterval(500);
    QObject::connect(&expiryTimer, &QTimer::timeout, &peers,
                     [&] { peers.expire(clock.elapsed()); });
    expiryTimer.start();

    // Export de l'état à chaque changement de la table. QSaveFile écrit un fichier
    // temporaire puis le renomme : un lecteur ne voit jamais un fichier à moitié écrit.
    const QString statePath = parser.value(stateOption);
    bool stateFailing = false;          // pour ne signaler un échec qu'une fois
    auto writeState = [&] {
        const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
        const QJsonObject state {
            {QStringLiteral("id"), identity.id},
            {QStringLiteral("name"), identity.name},
            {QStringLiteral("updated"), nowUtc.toString(Qt::ISODateWithMs)},
            {QStringLiteral("peers"), peers.toJson(clock.elapsed(), nowUtc)},
        };
        QSaveFile file(statePath);
        if (file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(state).toJson()) >= 0
            && file.commit()) {
            stateFailing = false;
            return;
        }
        if (!stateFailing)
            qWarning().noquote() << "écriture impossible :" << statePath << ":" << file.errorString();
        stateFailing = true;
    };
    QObject::connect(&peers, &PeerTable::changed, &peers, writeState);
    writeState();                       // fichier présent dès le démarrage, sans pair

    heartbeat.start();

    const int code = app.exec();        // boucle d'événements de Qt
    qInfo("meshd arrêté proprement");
    return code;
}
