#include "heartbeat.h"

#include <QDebug>
#include <QLoggingCategory>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QRandomGenerator>

#include <cmath>
#include <ctime>

// Journal détaillé (un message par datagramme), désactivé par défaut.
// Pour l'activer : QT_LOGGING_RULES="meshd.net.debug=true"
Q_LOGGING_CATEGORY(lcNet, "meshd.net", QtInfoMsg)

// Temps écoulé depuis le démarrage du nœud, en secondes
static qint64 nodeUptime()
{
    timespec ts {};
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return ts.tv_sec;
}

Heartbeat::Heartbeat(const Config &config, const Identity &identity, QObject *parent)
    : QObject(parent), m_config(config), m_identity(identity),
      m_boot(QRandomGenerator::system()->generate())
{
    m_sendTimer.setInterval(m_config.intervalMs);
    connect(&m_sendTimer, &QTimer::timeout, this, &Heartbeat::send);

    m_retryTimer.setInterval(2000);
    m_retryTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &Heartbeat::trySetup);

    connect(&m_socket, &QUdpSocket::readyRead, this, &Heartbeat::readPending);
}

void Heartbeat::start()
{
    trySetup();
}

void Heartbeat::trySetup()
{
    // L'interface du maillage peut ne pas encore exister au démarrage
    const QNetworkInterface iface = QNetworkInterface::interfaceFromName(m_config.interface);
    QString problem;
    if (!iface.isValid())
        problem = QStringLiteral("interface %1 introuvable").arg(m_config.interface);
    else if (m_socket.state() != QAbstractSocket::BoundState
             && !m_socket.bind(QHostAddress::AnyIPv6, m_config.port,
                               QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
        problem = QStringLiteral("port %1 : %2").arg(m_config.port).arg(m_socket.errorString());
    else if (!m_socket.joinMulticastGroup(Group, iface))
        problem = QStringLiteral("groupe %1 sur %2 : %3")
                      .arg(Group.toString(), m_config.interface, m_socket.errorString());

    if (!problem.isEmpty()) {
        if (!m_setupFailing)
            qWarning().noquote() << problem << "; nouvel essai toutes les 2 s";
        m_setupFailing = true;
        m_retryTimer.start();
        return;
    }
    m_setupFailing = false;

    m_socket.setMulticastInterface(iface);                              // envoi par bat0
    m_socket.setSocketOption(QAbstractSocket::MulticastLoopbackOption, 0); // pas d'écho à soi-même
    qInfo().noquote().nospace() << "groupe " << Group.toString() << " rejoint sur "
                                << m_config.interface << ", port " << m_config.port;
    send();
    m_sendTimer.start();
}

void Heartbeat::send()
{
    ++m_seq;
    const qint64 uptime = nodeUptime();

    // Position simulée : chaque nœud tourne lentement sur un cercle
    // d'environ 200 m de rayon, autour d'un centre propre à son identifiant
    const double angle = double(uptime) / 600.0 + m_identity.id;
    const double lat = 45.0 + 0.01 * m_identity.id + 0.002 * std::sin(angle);
    const double lon = 5.0 + 0.002 * std::cos(angle);

    // Initialisation désignée (C++20) : chaque champ est nommé
    const Message message {
        .id = m_identity.id,
        .name = m_identity.name,
        .boot = m_boot,
        .seq = m_seq,
        .uptime = uptime,
        .interval = m_config.intervalMs / 1000,
        // Réseau interne du nœud (routé à l'étape 5) : 10.<id>.0.0/16
        .subnets = {QStringLiteral("10.%1.0.0/16").arg(m_identity.id)},
        .lat = std::round(lat * 1e6) / 1e6,
        .lon = std::round(lon * 1e6) / 1e6,
    };
    const QByteArray data = message.toJson();

    if (m_socket.writeDatagram(data, Group, m_config.port) != data.size()) {
        if (!m_sendFailing)
            qWarning().noquote() << "envoi impossible :" << m_socket.errorString();
        m_sendFailing = true;
        return;
    }
    if (m_sendFailing)
        qInfo("envoi rétabli");
    m_sendFailing = false;
    qCDebug(lcNet).noquote() << "envoyé :" << data;
}

void Heartbeat::readPending()
{
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket.receiveDatagram();
        const std::optional<Message> msg = Message::fromJson(datagram.data());
        if (!msg) {
            qWarning().noquote() << "message invalide de" << datagram.senderAddress().toString();
            continue;
        }
        if (msg->id == m_identity.id)
            continue;                                   // notre propre message

        qCDebug(lcNet).noquote().nospace()
            << "reçu de " << msg->name << " (" << datagram.senderAddress().toString()
            << ") : seq " << msg->seq << ", uptime " << msg->uptime << " s";
        emit messageReceived(*msg, datagram.senderAddress());
    }
}
