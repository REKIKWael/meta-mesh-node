// meshd : démon du nœud de maillage (étape 4).
// Version 0.3 : configuration (/etc/meshd.conf), arrêt propre sur SIGTERM ou SIGINT,
// messages de vie en UDP multicast IPv6 sur l'interface du maillage.

#include "config.h"
#include "heartbeat.h"
#include "identity.h"
#include "signalwatcher.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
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

    // Options : --help, --version, --config <fichier> et --identity <fichier>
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
    parser.addOption(configOption);
    parser.addOption(identityOption);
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

    Heartbeat heartbeat(config, identity);
    heartbeat.start();

    const int code = app.exec();        // boucle d'événements de Qt
    qInfo("meshd arrêté proprement");
    return code;
}
