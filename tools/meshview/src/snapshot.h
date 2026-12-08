#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <optional>

// Numéro du nœud d'une adresse MAC du banc de test, 02:00:00:00:<nœud>:<voisin>
// en hexadécimal (voir scripts/run-node.sh) ; 0 si l'adresse ne suit pas ce modèle
int nodeIdFromMac(QStringView mac);

// Un pair, tel que le voit meshd sur le nœud qui a répondu
struct PeerView {
    int id = 0;
    QString name;
    bool up = false;                // état "up" ; sinon perdu ("lost")
    bool hasPosition = false;
    double lat = 0;
    double lon = 0;
    quint32 boot = 0;               // tiré au hasard à chaque démarrage de meshd
    qint64 uptime = 0;              // secondes, au dernier message reçu
    qint64 missed = 0;              // messages manqués
    QDateTime lastSeen;
};

// Voisin direct dans BATMAN-adv, avec la qualité du lien vers lui (tq, 0 à 255)
struct Neighbor {
    int id = 0;
    QString iface;                  // carte de maillage du nœud qui a répondu
    int tq = 0;
};

// Port du switch br0 et ses compteurs
struct Port {
    QString name;                   // vid-cam1, cmd-calc, trk-poste1, bat0.20…
    QList<int> vlans;
    int pvid = 0;                   // VLAN des trames sans étiquette ; 0 pour un trunk
    bool up = false;
    quint64 rxBytes = 0;            // reçus par le switch sur ce port
    quint64 txBytes = 0;            // envoyés par le switch sur ce port
    QStringList addresses;          // adresses de l'équipement branché (inventaire), « 10.20.1.1/16 »
};

// Adresse du nœud sur bat0
struct NodeAddress {
    QString family;                 // inet, inet6
    QString local;                  // 10.99.0.1, fd…::1, fe80::…
    int prefixLength = 0;
    QString scope;                  // global, link
};

// Abonnement multicast appris par le switch (IGMP snooping)
struct Subscription {
    QString group;                  // 239.1.1.1…
    QString port;
    int vlan = 0;
};

// Document d'un nœud (mesh-statusd), lu et vérifié
struct NodeSnapshot {
    int id = 0;
    QString name;
    qint64 toolsAgeMs = -1;         // âge des sorties de batctl, bridge et ip
    bool meshdAvailable = false;
    QList<NodeAddress> addresses;   // vide si le nœud ne les envoie pas
    QList<PeerView> peers;
    QList<Neighbor> neighbors;
    QList<Port> ports;
    QList<Subscription> subscriptions;

    static std::optional<NodeSnapshot> fromJson(const QByteArray &json, QString *error);
};
