#pragma once

#include "meshstate.h"
#include "nodeclient.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Lien entre les nœuds et l'écran QML : interroge chaque nœud à intervalle
// régulier, fusionne les documents (MeshState) et publie le résultat sous une
// forme lisible en QML (listes de dictionnaires)
class Supervisor : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList nodes READ nodes NOTIFY changed)
    Q_PROPERTY(QVariantList links READ links NOTIFY changed)
    Q_PROPERTY(QVariantList alerts READ alerts NOTIFY changed)
    Q_PROPERTY(int intervalMs READ intervalMs CONSTANT)

public:
    struct Endpoint {
        int id;
        QString host;
        quint16 port;
    };

    Supervisor(const QList<Endpoint> &endpoints, int intervalMs, QObject *parent = nullptr);

    QVariantList nodes() const { return m_nodes; }
    QVariantList links() const { return m_links; }
    QVariantList alerts() const { return m_alerts; }
    int intervalMs() const { return m_intervalMs; }

    // Ports et abonnements multicast d'un nœud (vue « switch et vidéo »)
    Q_INVOKABLE QVariantMap nodeDetail(int id) const;
    // Acquitte toutes les alertes présentes (bouton de la vue « alertes »)
    Q_INVOKABLE void acknowledgeAlerts();

signals:
    void changed();

private:
    void onReceived(int id, const QByteArray &document);
    void onFailed(int id, const QString &error);
    void publish();

    QList<NodeClient *> m_clients;
    MeshState m_state;
    QElapsedTimer m_clock;
    QTimer m_pollTimer;
    QTimer m_tickTimer;             // republie chaque seconde, pour l'âge des données
    int m_intervalMs;
    QVariantList m_nodes;
    QVariantList m_links;
    QVariantList m_alerts;
};
