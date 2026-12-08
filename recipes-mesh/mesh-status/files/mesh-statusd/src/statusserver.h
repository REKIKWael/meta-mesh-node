#pragma once

#include "document.h"
#include "identity.h"
#include "toolcache.h"
#include "toolrunner.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QTimer>

class QTcpSocket;

struct ServerOptions {
    QString peersPath = QStringLiteral("/run/meshd/peers.json");
    QString devicesPath = QStringLiteral("/run/mesh-lan-sim/devices.json");
    qint64 refreshMs = 5000;        // âge maximal des sorties des outils
    qint64 idleExitMs = 120000;     // arrêt après ce délai sans connexion (0 : jamais)
};

// Répond à chaque connexion par un document JSON (voir document.h), puis la ferme.
// peers.json et l'inventaire des équipements sont relus à chaque fois ; les outils ne sont relancés que si leurs
// sorties ont plus de refreshMs. Pendant qu'ils tournent, on répond avec les
// sorties précédentes : seule la toute première connexion attend les outils.
class StatusServer : public QObject
{
    Q_OBJECT
public:
    StatusServer(const Identity &identity, const ServerOptions &options, QObject *parent = nullptr);

    // Socket d'écoute déjà ouvert (transmis par systemd)
    bool useListeningSocket(int fd);
    // Écoute directe, pour les essais sur le PC
    bool listenLocal(quint16 port);
    QString errorString() const { return m_server.errorString(); }

private:
    void onNewConnection();
    void onToolsFinished(const ToolOutputs &outputs);
    void answer(QTcpSocket *socket);

    Identity m_identity;
    ServerOptions m_options;
    QTcpServer m_server;
    ToolRunner m_tools;
    ToolCache m_cache;
    QElapsedTimer m_clock;
    QTimer m_idle;
    QList<QPointer<QTcpSocket>> m_waiting;  // connexions arrivées avant les premières sorties
};
