// mesh-statusd : état du nœud pour l'écran de supervision (meshview).
//
// Lancé par systemd à la première connexion sur le port 4243 (mesh-status.socket),
// qui lui transmet le socket d'écoute ; il répond ensuite à toutes les connexions
// et s'arrête seul après 2 min sans connexion. Lecture seule.

#include "identity.h"
#include "statusserver.h"

#include <QCommandLineParser>
#include <QCoreApplication>

#include <fcntl.h>
#include <unistd.h>

namespace {

// Socket d'écoute transmis par systemd (protocole sd_listen_fds) : variables
// LISTEN_PID et LISTEN_FDS, premier descripteur 3. Retourne -1 s'il n'y en a pas.
int systemdSocket()
{
    constexpr int FirstFd = 3;
    const bool forUs = qEnvironmentVariableIntValue("LISTEN_PID") == int(getpid());
    const bool oneFd = qEnvironmentVariableIntValue("LISTEN_FDS") >= 1;
    // Les outils lancés ensuite ne doivent hériter ni des variables ni du socket
    qunsetenv("LISTEN_PID");
    qunsetenv("LISTEN_FDS");
    qunsetenv("LISTEN_FDNAMES");
    if (!forUs || !oneFd)
        return -1;
    fcntl(FirstFd, F_SETFD, FD_CLOEXEC);
    return FirstFd;
}

}   // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("mesh-statusd"));
    QCoreApplication::setApplicationVersion(QStringLiteral(STATUSD_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("État du nœud pour l'écran de supervision"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption peersOpt(QStringLiteral("peers"),
        QStringLiteral("Fichier d'état de meshd."), QStringLiteral("fichier"),
        QStringLiteral("/run/meshd/peers.json"));
    const QCommandLineOption devicesOpt(QStringLiteral("devices"),
        QStringLiteral("Inventaire des équipements du switch (mesh-lan-sim)."), QStringLiteral("fichier"),
        QStringLiteral("/run/mesh-lan-sim/devices.json"));
    const QCommandLineOption identityOpt(QStringLiteral("identity"),
        QStringLiteral("Identité du nœud."), QStringLiteral("fichier"),
        QStringLiteral("/run/node-identity/env"));
    const QCommandLineOption refreshOpt(QStringLiteral("refresh"),
        QStringLiteral("Âge maximal des sorties des outils, en secondes."), QStringLiteral("s"),
        QStringLiteral("5"));
    const QCommandLineOption idleOpt(QStringLiteral("idle-exit"),
        QStringLiteral("Arrêt après ce délai sans connexion, en secondes (0 : jamais)."),
        QStringLiteral("s"), QStringLiteral("120"));
    const QCommandLineOption listenOpt(QStringLiteral("listen"),
        QStringLiteral("Sans systemd : écouter sur 127.0.0.1, à ce port (essais)."),
        QStringLiteral("port"));
    parser.addOptions({peersOpt, devicesOpt, identityOpt, refreshOpt, idleOpt, listenOpt});
    parser.process(app);

    ServerOptions options;
    options.peersPath = parser.value(peersOpt);
    options.devicesPath = parser.value(devicesOpt);
    options.refreshMs = qint64(parser.value(refreshOpt).toDouble() * 1000);
    options.idleExitMs = qint64(parser.value(idleOpt).toDouble() * 1000);
    if (options.refreshMs < 0 || options.idleExitMs < 0) {
        qCritical("--refresh et --idle-exit doivent être positifs");
        return 2;
    }

    StatusServer server(Identity::load(parser.value(identityOpt)), options);

    const int fd = systemdSocket();
    if (fd >= 0) {
        if (!server.useListeningSocket(fd)) {
            qCritical("socket transmis par systemd inutilisable : %s", qPrintable(server.errorString()));
            return 1;
        }
        qInfo("prêt : socket transmis par systemd");
    } else if (parser.isSet(listenOpt)) {
        const quint16 port = quint16(parser.value(listenOpt).toUInt());
        if (port == 0 || !server.listenLocal(port)) {
            qCritical("écoute impossible sur 127.0.0.1:%s : %s",
                      qPrintable(parser.value(listenOpt)), qPrintable(server.errorString()));
            return 1;
        }
        qInfo("prêt : 127.0.0.1:%u", port);
    } else {
        qCritical("pas de socket transmis par systemd : lancer par mesh-status.socket, ou avec --listen");
        return 2;
    }

    return app.exec();
}
