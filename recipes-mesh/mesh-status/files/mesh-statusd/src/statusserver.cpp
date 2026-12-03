#include "statusserver.h"

#include <QCoreApplication>
#include <QFile>
#include <QTcpSocket>

#include <utility>

StatusServer::StatusServer(const Identity &identity, const ServerOptions &options, QObject *parent)
    : QObject(parent)
    , m_identity(identity)
    , m_options(options)
    , m_cache(options.refreshMs)
{
    m_clock.start();
    connect(&m_server, &QTcpServer::newConnection, this, &StatusServer::onNewConnection);
    connect(&m_tools, &ToolRunner::finished, this, &StatusServer::onToolsFinished);

    m_idle.setSingleShot(true);
    m_idle.setInterval(int(options.idleExitMs));
    connect(&m_idle, &QTimer::timeout, this, [this] {
        if (m_tools.isRunning() || !m_waiting.isEmpty()) {
            m_idle.start();
            return;
        }
        qInfo("aucune connexion depuis %lld s : arrêt (le socket relancera le démon)",
              m_options.idleExitMs / 1000);
        QCoreApplication::quit();
    });
    if (m_options.idleExitMs > 0)
        m_idle.start();
}

bool StatusServer::useListeningSocket(int fd)
{
    return m_server.setSocketDescriptor(fd);
}

bool StatusServer::listenLocal(quint16 port)
{
    return m_server.listen(QHostAddress::LocalHost, port);
}

void StatusServer::onNewConnection()
{
    if (m_options.idleExitMs > 0)
        m_idle.start();

    const qint64 now = m_clock.elapsed();
    if (m_cache.isStale(now))
        m_tools.start();                        // sans effet s'ils tournent déjà

    while (QTcpSocket *socket = m_server.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        if (m_cache.hasData())
            answer(socket);
        else
            m_waiting.append(socket);
    }
}

void StatusServer::onToolsFinished(const ToolOutputs &outputs)
{
    m_cache.store(outputs, m_clock.elapsed());
    const QList<QPointer<QTcpSocket>> waiting = std::exchange(m_waiting, {});
    for (const QPointer<QTcpSocket> &socket : waiting) {
        if (socket)
            answer(socket);
    }
}

void StatusServer::answer(QTcpSocket *socket)
{
    QByteArray peers;
    QFile file(m_options.peersPath);
    if (file.open(QIODevice::ReadOnly))
        peers = file.read(1 << 20);             // 1 Mo au plus

    socket->write(buildDocument(m_identity.id, m_identity.name, peers,
                                m_cache.outputs(), m_cache.ageMs(m_clock.elapsed())));
    socket->disconnectFromHost();               // après l'envoi de tout le document
}
