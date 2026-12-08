#include "nodeclient.h"

#include <utility>

NodeClient::NodeClient(int id, const QString &host, quint16 port, QObject *parent, int timeoutMs)
    : QObject(parent)
    , m_id(id)
    , m_host(host)
    , m_port(port)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(timeoutMs);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        finish(QStringLiteral("pas de réponse en %1 s").arg(m_timeout.interval() / 1000.0));
    });

    // Les gestionnaires ignorent le socket hors d'une demande : finish() le coupe
    // par abort(), qui émet aussitôt disconnected sur un socket déjà fermé
    connect(&m_socket, &QTcpSocket::readyRead, this, [this] {
        if (!m_busy)
            return;
        m_buffer += m_socket.readAll();
        if (m_buffer.size() > MaxDocumentBytes)
            finish(QStringLiteral("document trop gros"));
    });
    // Le nœud ferme la connexion une fois le document envoyé
    connect(&m_socket, &QTcpSocket::disconnected, this, [this] {
        if (!m_busy)
            return;
        m_buffer += m_socket.readAll();
        finish(m_buffer.isEmpty() ? QStringLiteral("connexion fermée sans données") : QString());
    });
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
        if (error == QAbstractSocket::RemoteHostClosedError)
            return;                                 // fin normale : traitée par disconnected
        finish(m_socket.errorString());
    });
}

void NodeClient::poll()
{
    if (m_busy)
        return;
    m_busy = true;
    m_buffer.clear();
    m_timeout.start();
    m_socket.connectToHost(m_host, m_port);
}

void NodeClient::finish(const QString &error)
{
    if (!m_busy)
        return;
    m_busy = false;
    m_timeout.stop();
    const QByteArray document = std::exchange(m_buffer, {});
    m_socket.abort();
    if (error.isEmpty())
        emit received(m_id, document);
    else
        emit failed(m_id, error);
}
