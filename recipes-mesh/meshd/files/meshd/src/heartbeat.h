// Messages de vie entre nœuds : toutes les intervalMs, un datagramme JSON
// envoyé en UDP multicast IPv6 sur l'interface du maillage ; réception de
// ceux des autres nœuds sur le même groupe et le même port.
#pragma once

#include "config.h"
#include "identity.h"
#include "message.h"

#include <QHostAddress>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>

class Heartbeat : public QObject
{
    Q_OBJECT

public:
    // Groupe multicast des messages de vie (voir README) :
    // ff12::/16 = portée lien-local, adresse non permanente (T=1, RFC 4291) ;
    // identifiant de groupe 0xFD004242, plage « Private Use » (RFC 10028).
    static inline const QHostAddress Group{QStringLiteral("ff12::fd00:4242")};

    Heartbeat(const Config &config, const Identity &identity, QObject *parent = nullptr);

    void start();

signals:
    // Message valable reçu d'un autre nœud
    void messageReceived(const Message &msg, const QHostAddress &from);

private:
    void trySetup();            // ouvre le socket et rejoint le groupe ; réessaie si besoin
    void send();                // envoie un message de vie
    void readPending();         // lit les messages reçus

    Config m_config;
    Identity m_identity;
    QUdpSocket m_socket;
    QTimer m_sendTimer;
    QTimer m_retryTimer;
    quint32 m_boot = 0;         // tiré au hasard à chaque démarrage de meshd
    quint64 m_seq = 0;          // numéro du dernier message envoyé
    bool m_setupFailing = false; // pour ne signaler un problème qu'une fois,
    bool m_sendFailing = false;  // et non toutes les 2 s
};
