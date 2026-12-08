#include "supervisor.h"

#include <QDateTime>

#include <algorithm>
#include <utility>

namespace {

QString meshName(NodeStatus::Mesh mesh)
{
    switch (mesh) {
    case NodeStatus::Mesh::Up: return QStringLiteral("up");
    case NodeStatus::Mesh::Lost: return QStringLiteral("lost");
    case NodeStatus::Mesh::Unknown: break;
    }
    return QStringLiteral("unknown");
}

QString levelName(Alert::Level level)
{
    switch (level) {
    case Alert::Level::Info: return QStringLiteral("info");
    case Alert::Level::Warning: return QStringLiteral("warning");
    case Alert::Level::Critical: return QStringLiteral("critical");
    }
    return {};
}

}   // namespace

Supervisor::Supervisor(const QList<Endpoint> &endpoints, int intervalMs, QObject *parent)
    : QObject(parent)
    , m_intervalMs(intervalMs)
{
    m_clock.start();
    // Joignable : un document de moins de 3 périodes, ou du délai d'un démarrage à froid
    m_state.setReachableWindowMs(std::max<qint64>(3 * intervalMs, NodeClient::TimeoutMs));

    for (const Endpoint &e : endpoints) {
        auto *client = new NodeClient(e.id, e.host, e.port, this);
        connect(client, &NodeClient::received, this, &Supervisor::onReceived);
        connect(client, &NodeClient::failed, this, &Supervisor::onFailed);
        m_clients.append(client);
    }

    m_pollTimer.setInterval(intervalMs);
    connect(&m_pollTimer, &QTimer::timeout, this, [this] {
        for (NodeClient *c : std::as_const(m_clients))
            c->poll();
    });
    m_pollTimer.start();
    for (NodeClient *c : std::as_const(m_clients))
        c->poll();                                  // premier passage sans attendre

    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, &Supervisor::publish);
    m_tickTimer.start();
}

void Supervisor::onReceived(int id, const QByteArray &document)
{
    QString error;
    const std::optional<NodeSnapshot> snapshot = NodeSnapshot::fromJson(document, &error);
    if (!snapshot) {
        onFailed(id, error);
        return;
    }
    m_state.update(*snapshot, m_clock.elapsed(), QDateTime::currentDateTime());
    publish();
}

void Supervisor::onFailed(int id, const QString &error)
{
    m_state.markUnreachable(id, error, m_clock.elapsed(), QDateTime::currentDateTime());
    publish();
}

void Supervisor::publish()
{
    const qint64 now = m_clock.elapsed();

    QVariantList nodes;
    for (const NodeStatus &n : m_state.nodes(now)) {
        nodes.append(QVariantMap{
            {QStringLiteral("id"), n.id},
            {QStringLiteral("name"), n.name},
            {QStringLiteral("reachable"), n.reachable},
            {QStringLiteral("screenError"), n.screenError},
            {QStringLiteral("dataAgeMs"), n.dataAgeMs},
            {QStringLiteral("mesh"), meshName(n.mesh)},
            {QStringLiteral("seenUpBy"), n.seenUpBy},
            {QStringLiteral("seenLostBy"), n.seenLostBy},
            {QStringLiteral("hasPosition"), n.hasPosition},
            {QStringLiteral("lat"), n.lat},
            {QStringLiteral("lon"), n.lon},
            {QStringLiteral("uptime"), n.uptime},
            {QStringLiteral("missed"), n.missed},
        });
    }
    m_nodes = nodes;

    QVariantList links;
    for (const Link &l : m_state.links(now)) {
        links.append(QVariantMap{
            {QStringLiteral("a"), l.a}, {QStringLiteral("b"), l.b},
            {QStringLiteral("tqAB"), l.tqAB}, {QStringLiteral("tqBA"), l.tqBA},
        });
    }
    m_links = links;

    QVariantList alerts;
    for (const Alert &a : m_state.alerts()) {
        alerts.append(QVariantMap{
            {QStringLiteral("time"), a.time.toString(QStringLiteral("HH:mm:ss"))},
            {QStringLiteral("level"), levelName(a.level)},
            {QStringLiteral("subject"), a.subject},
            {QStringLiteral("text"), a.text},
            {QStringLiteral("observers"), a.observers},
            {QStringLiteral("acknowledged"), a.acknowledged},
        });
    }
    m_alerts = alerts;

    emit changed();
}

void Supervisor::acknowledgeAlerts()
{
    if (m_state.acknowledgeAll() > 0)
        publish();
}

QVariantMap Supervisor::nodeDetail(int id) const
{
    QVariantList ports;
    for (const PortStatus &p : m_state.ports(id)) {
        QVariantList vlans;
        for (const int v : p.port.vlans)
            vlans.append(v);
        ports.append(QVariantMap{
            {QStringLiteral("name"), p.port.name},
            {QStringLiteral("role"), p.role},
            {QStringLiteral("device"), p.device},
            {QStringLiteral("up"), p.port.up},
            {QStringLiteral("vlans"), vlans},
            {QStringLiteral("pvid"), p.port.pvid},
            {QStringLiteral("rxRate"), p.rxRate},
            {QStringLiteral("txRate"), p.txRate},
            {QStringLiteral("addresses"), p.port.addresses},
        });
    }
    QVariantList addresses;
    for (const NodeAddress &a : m_state.addresses(id)) {
        addresses.append(QVariantMap{
            {QStringLiteral("family"), a.family},
            {QStringLiteral("local"), a.local},
            {QStringLiteral("prefixLength"), a.prefixLength},
            {QStringLiteral("scope"), a.scope},
        });
    }
    QVariantList subscriptions;
    for (const Subscription &s : m_state.subscriptions(id)) {
        subscriptions.append(QVariantMap{
            {QStringLiteral("group"), s.group},
            {QStringLiteral("port"), s.port},
            {QStringLiteral("vlan"), s.vlan},
        });
    }
    return {{QStringLiteral("ports"), ports}, {QStringLiteral("subscriptions"), subscriptions},
            {QStringLiteral("addresses"), addresses}};
}
