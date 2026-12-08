#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTcpSocket>
#include <QTimer>

// Interroge un nœud : une connexion TCP, un document JSON en retour, puis le
// nœud ferme la connexion (mesh-statusd). Une demande à la fois.
class NodeClient : public QObject
{
    Q_OBJECT
public:
    // Délai de réponse : le premier document d'un démon arrêté peut demander
    // une quinzaine de secondes sous émulation (démarrage et premiers outils)
    static constexpr int TimeoutMs = 20000;
    static constexpr int MaxDocumentBytes = 4 << 20;

    NodeClient(int id, const QString &host, quint16 port, QObject *parent = nullptr,
               int timeoutMs = TimeoutMs);

    int id() const { return m_id; }
    QString endpoint() const { return m_host + u':' + QString::number(m_port); }

    // Lance une demande ; sans effet si la précédente n'est pas finie
    void poll();

signals:
    void received(int id, const QByteArray &document);
    void failed(int id, const QString &error);

private:
    void finish(const QString &error);

    int m_id;
    QString m_host;
    quint16 m_port;
    QTcpSocket m_socket;
    QTimer m_timeout;
    QByteArray m_buffer;
    bool m_busy = false;
};
