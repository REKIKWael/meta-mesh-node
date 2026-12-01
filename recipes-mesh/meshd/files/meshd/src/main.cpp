// meshd : démon du nœud de maillage (étape 4).
// Version 0.2 : configuration (/etc/meshd.conf) et arrêt propre sur SIGTERM ou SIGINT.

#include "config.h"
#include "signalwatcher.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QSysInfo>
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

    // Options : --help, --version et --config <fichier>
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Démon du nœud de maillage"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption configOption(
        {QStringLiteral("c"), QStringLiteral("config")},
        QStringLiteral("Fichier de configuration (par défaut : /etc/meshd.conf)."),
        QStringLiteral("fichier"), QStringLiteral("/etc/meshd.conf"));
    parser.addOption(configOption);
    parser.process(app);

    Config config;
    QString error;
    if (!config.load(parser.value(configOption), &error)) {
        qCritical().noquote() << "configuration invalide :" << error;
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
        << "meshd " << MESHD_VERSION << " démarré sur " << QSysInfo::machineHostName()
        << " : interface " << config.interface << ", port " << config.port
        << ", un message toutes les " << config.intervalMs / 1000 << " s";

    const int code = app.exec();        // boucle d'événements de Qt
    qInfo("meshd arrêté proprement");
    return code;
}
