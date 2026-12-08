#pragma once

#include "snapshot.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// Un nœud tel que l'écran le présente : fusion de son propre document et de
// ce qu'en disent les autres nœuds
struct NodeStatus {
    int id = 0;
    QString name;
    bool reachable = false;         // l'écran a reçu son document récemment
    QString screenError;            // dernière erreur de connexion de l'écran
    qint64 dataAgeMs = -1;          // âge du dernier document reçu ; -1 : jamais reçu
    enum class Mesh { Unknown, Up, Lost } mesh = Mesh::Unknown;
    QStringList seenUpBy;           // nœuds dont meshd le voit en ligne
    QStringList seenLostBy;         // nœuds dont meshd l'a perdu
    bool hasPosition = false;
    double lat = 0;
    double lon = 0;
    qint64 uptime = -1;             // secondes ; -1 : inconnu
    qint64 missed = 0;              // messages manqués, au plus haut chez les autres nœuds
};

// Lien du maillage entre deux voisins directs (a < b), avec sa qualité dans
// chaque sens (tq de 0 à 255, -1 si ce sens n'est pas connu)
struct Link {
    int a = 0;
    int b = 0;
    int tqAB = -1;                  // qualité du lien vue par a
    int tqBA = -1;                  // vue par b
};

// Alerte déduite d'un changement d'état ; un même événement vu par plusieurs
// nœuds ne donne qu'une alerte, avec la liste de ses témoins
struct Alert {
    enum class Level { Info, Warning, Critical };
    enum class Kind { Joined, Lost, Restarted, Unreachable, Reachable };
    QDateTime time;
    Level level = Level::Info;
    Kind kind = Kind::Joined;
    int subject = 0;                // nœud concerné
    QString text;
    QStringList observers;          // nœuds qui l'ont constaté ; « écran » pour l'écran
    qint64 atMs = 0;                // horloge monotone de l'écran, pour regrouper les témoins
    bool acknowledged = false;      // acquittée par l'opérateur
};

// Port d'un nœud, avec son débit déduit de deux relevés successifs
struct PortStatus {
    Port port;
    QString role;                   // commande, vidéo, trunk, maillage, autre
    QString device;                 // équipement branché (cam1, poste2…) ou VLAN du maillage
    double rxRate = -1;             // octets/s reçus par le switch ; -1 : inconnu
    double txRate = -1;             // octets/s envoyés par le switch
};

// Fusion des documents reçus. Seuls comptent les témoins « frais » : un nœud
// que l'écran ne joint plus ne dit plus rien des autres (son dernier document
// est périmé). Le temps est passé en paramètre : nowMs, horloge
// monotone en ms (âges, débits, regroupement) ; now, heure affichée des alertes.
class MeshState
{
public:
    // Un nœud est « joignable » si son dernier document a moins de ce délai
    void setReachableWindowMs(qint64 ms) { m_reachableWindowMs = ms; }

    void update(const NodeSnapshot &snapshot, qint64 nowMs, const QDateTime &now);
    void markUnreachable(int id, const QString &error, qint64 nowMs, const QDateTime &now);

    QList<NodeStatus> nodes(qint64 nowMs) const;
    QList<Link> links(qint64 nowMs) const;
    QList<PortStatus> ports(int id) const;
    QList<Subscription> subscriptions(int id) const;
    QList<NodeAddress> addresses(int id) const;
    const QList<Alert> &alerts() const { return m_alerts; }    // la plus récente en premier
    // Acquitte toutes les alertes présentes ; un nouveau témoin d'une alerte
    // acquittée ne la fait pas revenir. Retourne le nombre d'alertes acquittées.
    int acknowledgeAll();

    static constexpr int MaxAlerts = 500;
    static constexpr qint64 GroupWindowMs = 60000;              // regroupement des témoins

private:
    struct Entry {
        NodeSnapshot snapshot;
        qint64 receivedMs = 0;
        qint64 countersMs = 0;          // date des compteurs : réception - âge des outils
        QHash<QString, double> rxRate;  // par port
        QHash<QString, double> txRate;
        bool reachable = false;         // dernière tentative réussie
        QString error;
    };

    void comparePeers(const NodeSnapshot &before, const NodeSnapshot &after, qint64 nowMs, const QDateTime &now);
    void addAlert(Alert::Kind kind, int subject, const QString &observer, qint64 nowMs, const QDateTime &now,
                  const QString &detail = QString());
    QString nameOf(int id) const;
    // Document récent et dernière tentative réussie : ses informations comptent
    bool isFresh(const Entry &e, qint64 nowMs) const;
    // Un autre témoin à jour que l'observateur voit-il ce nœud en ligne ?
    bool seenUpElsewhere(int subject, int observer, qint64 nowMs) const;
    bool hasRecentAlert(Alert::Kind kind, int subject, qint64 nowMs) const;

    QHash<int, Entry> m_entries;        // nœuds dont l'écran a reçu au moins un document
    QHash<int, QString> m_names;        // noms connus, y compris par les autres nœuds
    QHash<int, QString> m_lastErrors;   // nœuds injoignables avant tout document
    QList<Alert> m_alerts;
    qint64 m_reachableWindowMs = 15000;
};
