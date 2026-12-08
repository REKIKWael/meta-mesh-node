#include "meshstate.h"

#include <QSet>

#include <algorithm>

namespace {

QString roleOf(const QString &port)
{
    if (port.startsWith(u"cmd-"))
        return QStringLiteral("commande");
    if (port.startsWith(u"vid-"))
        return QStringLiteral("vidéo");
    if (port.startsWith(u"trk-"))
        return QStringLiteral("trunk");
    if (port.startsWith(u"bat0."))
        return QStringLiteral("maillage");
    return QStringLiteral("autre");
}

QString deviceOf(const QString &port)
{
    if (port.startsWith(u"bat0."))
        return QStringLiteral("VLAN ") + port.sliced(5) + QStringLiteral(" du maillage");
    const qsizetype dash = port.indexOf(u'-');
    return dash > 0 ? port.sliced(dash + 1) : port;
}

}   // namespace

bool MeshState::isFresh(const Entry &e, qint64 nowMs) const
{
    return e.reachable && nowMs - e.receivedMs < m_reachableWindowMs;
}

bool MeshState::seenUpElsewhere(int subject, int observer, qint64 nowMs) const
{
    for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it) {
        if (it.key() == observer || it.key() == subject || !isFresh(*it, nowMs))
            continue;
        for (const PeerView &p : it->snapshot.peers) {
            if (p.id == subject && p.up)
                return true;
        }
    }
    return false;
}

bool MeshState::hasRecentAlert(Alert::Kind kind, int subject, qint64 nowMs) const
{
    for (const Alert &a : m_alerts) {
        if (nowMs - a.atMs > GroupWindowMs)
            break;
        if (a.kind == kind && a.subject == subject)
            return true;
    }
    return false;
}

QString MeshState::nameOf(int id) const
{
    const QString name = m_names.value(id);
    return name.isEmpty() ? QStringLiteral("node-%1").arg(id) : name;
}

void MeshState::addAlert(Alert::Kind kind, int subject, const QString &observer, qint64 nowMs,
                         const QDateTime &now, const QString &detail)
{
    // Même événement, même nœud, constaté par un autre témoin depuis peu : on
    // ajoute le témoin à l'alerte existante
    for (Alert &a : m_alerts) {
        if (nowMs - a.atMs > GroupWindowMs)
            break;                                  // les suivantes sont plus anciennes
        if (a.kind == kind && a.subject == subject) {
            if (!a.observers.contains(observer))
                a.observers.append(observer);
            return;
        }
    }

    Alert a;
    a.time = now;
    a.atMs = nowMs;
    a.kind = kind;
    a.subject = subject;
    a.observers = {observer};
    const QString who = nameOf(subject);
    switch (kind) {
    case Alert::Kind::Joined:
        a.level = Alert::Level::Info;
        a.text = who + QStringLiteral(" a rejoint le maillage");
        break;
    case Alert::Kind::Lost:
        a.level = Alert::Level::Critical;
        a.text = who + QStringLiteral(" est perdu : plus aucun message");
        break;
    case Alert::Kind::Restarted:
        a.level = Alert::Level::Warning;
        a.text = who + QStringLiteral(" a redémarré");
        break;
    case Alert::Kind::Unreachable:
        a.level = Alert::Level::Warning;
        a.text = who + QStringLiteral(" ne répond plus à l'écran") +
                 (detail.isEmpty() ? QString() : QStringLiteral(" (") + detail + u')');
        break;
    case Alert::Kind::Reachable:
        a.level = Alert::Level::Info;
        a.text = who + QStringLiteral(" répond de nouveau à l'écran");
        break;
    }
    m_alerts.prepend(a);
    if (m_alerts.size() > MaxAlerts)
        m_alerts.removeLast();
}

int MeshState::acknowledgeAll()
{
    int count = 0;
    for (Alert &a : m_alerts) {
        count += !a.acknowledged;
        a.acknowledged = true;
    }
    return count;
}

void MeshState::comparePeers(const NodeSnapshot &before, const NodeSnapshot &after, qint64 nowMs,
                             const QDateTime &now)
{
    QHash<int, PeerView> previous;
    for (const PeerView &p : before.peers)
        previous.insert(p.id, p);

    for (const PeerView &p : after.peers) {
        const auto it = previous.constFind(p.id);
        if (it == previous.cend()) {
            // Pair absent de la table précédente. Si un autre témoin à jour le
            // voit déjà en ligne, c'est l'observateur qui le découvre (son meshd
            // vient de redémarrer, table vide) : pas d'alerte. Sinon, c'est un
            // nœud qui arrive ; les témoins suivants rejoignent l'alerte.
            if (p.up && (hasRecentAlert(Alert::Kind::Joined, p.id, nowMs)
                         || !seenUpElsewhere(p.id, after.id, nowMs)))
                addAlert(Alert::Kind::Joined, p.id, after.name, nowMs, now);
            continue;
        }
        if (it->up && !p.up)
            addAlert(Alert::Kind::Lost, p.id, after.name, nowMs, now);
        else if (!it->up && p.up)
            addAlert(Alert::Kind::Joined, p.id, after.name, nowMs, now);
        if (it->boot != 0 && p.boot != 0 && it->boot != p.boot)
            addAlert(Alert::Kind::Restarted, p.id, after.name, nowMs, now);
    }
}

void MeshState::update(const NodeSnapshot &snapshot, qint64 nowMs, const QDateTime &now)
{
    m_names.insert(snapshot.id, snapshot.name);
    for (const PeerView &p : snapshot.peers) {
        if (!p.name.isEmpty())
            m_names.insert(p.id, p.name);
    }
    m_lastErrors.remove(snapshot.id);

    const auto it = m_entries.find(snapshot.id);
    if (it == m_entries.end()) {
        // Premier document de ce nœud : état de départ, sans alerte
        Entry e;
        e.snapshot = snapshot;
        e.receivedMs = nowMs;
        e.countersMs = nowMs - std::max<qint64>(snapshot.toolsAgeMs, 0);
        e.reachable = true;
        m_entries.insert(snapshot.id, e);
        return;
    }

    Entry &e = *it;
    if (!e.reachable)
        addAlert(Alert::Kind::Reachable, snapshot.id, QStringLiteral("écran"), nowMs, now);
    comparePeers(e.snapshot, snapshot, nowMs, now);

    // Débits : écart des compteurs entre deux relevés des outils. Si le démon a
    // renvoyé les mêmes sorties (moins de 5 s), on garde les débits précédents.
    const qint64 countersMs = nowMs - std::max<qint64>(snapshot.toolsAgeMs, 0);
    const qint64 dt = countersMs - e.countersMs;
    if (dt >= 500) {
        QHash<QString, const Port *> old;
        for (const Port &p : e.snapshot.ports)
            old.insert(p.name, &p);
        QHash<QString, double> rx, tx;
        for (const Port &p : snapshot.ports) {
            const Port *o = old.value(p.name);
            if (o && p.rxBytes >= o->rxBytes && p.txBytes >= o->txBytes) {   // pas de remise à zéro
                rx.insert(p.name, double(p.rxBytes - o->rxBytes) * 1000.0 / double(dt));
                tx.insert(p.name, double(p.txBytes - o->txBytes) * 1000.0 / double(dt));
            }
        }
        e.rxRate = rx;
        e.txRate = tx;
        e.countersMs = countersMs;
        e.snapshot = snapshot;
    } else {
        // Mêmes compteurs : on garde les anciens pour le prochain calcul
        const QList<Port> ports = e.snapshot.ports;
        e.snapshot = snapshot;
        e.snapshot.ports = ports;
    }
    e.receivedMs = nowMs;
    e.reachable = true;
    e.error.clear();
}

void MeshState::markUnreachable(int id, const QString &error, qint64 nowMs, const QDateTime &now)
{
    const auto it = m_entries.find(id);
    if (it == m_entries.end()) {
        m_lastErrors.insert(id, error);         // jamais joint : pas d'alerte
        return;
    }
    if (it->reachable)
        addAlert(Alert::Kind::Unreachable, id, QStringLiteral("écran"), nowMs, now, error);
    it->reachable = false;
    it->error = error;
}

QList<NodeStatus> MeshState::nodes(qint64 nowMs) const
{
    // Tous les nœuds connus : ceux qui ont répondu, et ceux que citent les autres
    QSet<int> ids;
    for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it) {
        ids.insert(it.key());
        for (const PeerView &p : it->snapshot.peers)
            ids.insert(p.id);
    }

    QList<NodeStatus> list;
    for (const int id : ids) {
        NodeStatus n;
        n.id = id;
        n.name = nameOf(id);

        const auto own = m_entries.constFind(id);
        if (own != m_entries.cend()) {
            n.dataAgeMs = nowMs - own->receivedMs;
            n.reachable = isFresh(*own, nowMs);
            n.screenError = own->error;
        } else {
            n.screenError = m_lastErrors.value(id);
        }

        // Ce qu'en disent les autres nœuds ; position et uptime : le message le plus récent
        QDateTime freshest;
        for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it) {
            if (it.key() == id || !isFresh(*it, nowMs))
                continue;
            for (const PeerView &p : it->snapshot.peers) {
                if (p.id != id)
                    continue;
                (p.up ? n.seenUpBy : n.seenLostBy).append(it->snapshot.name);
                n.missed = std::max(n.missed, p.missed);
                if (p.hasPosition && (!freshest.isValid() || p.lastSeen > freshest)) {
                    freshest = p.lastSeen;
                    n.hasPosition = true;
                    n.lat = p.lat;
                    n.lon = p.lon;
                    n.uptime = p.uptime;
                }
            }
        }
        n.seenUpBy.sort();
        n.seenLostBy.sort();
        if (!n.seenUpBy.isEmpty())
            n.mesh = NodeStatus::Mesh::Up;
        else if (!n.seenLostBy.isEmpty())
            n.mesh = NodeStatus::Mesh::Lost;
        list.append(n);
    }
    std::sort(list.begin(), list.end(), [](const NodeStatus &a, const NodeStatus &b) { return a.id < b.id; });
    return list;
}

QList<Link> MeshState::links(qint64 nowMs) const
{
    QHash<QPair<int, int>, Link> byPair;
    for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it) {
        if (!isFresh(*it, nowMs))
            continue;
        const int self = it.key();
        for (const Neighbor &nb : it->snapshot.neighbors) {
            const int a = std::min(self, nb.id);
            const int b = std::max(self, nb.id);
            Link &l = byPair[{a, b}];
            l.a = a;
            l.b = b;
            (self == a ? l.tqAB : l.tqBA) = nb.tq;
        }
    }
    QList<Link> list = byPair.values();
    std::sort(list.begin(), list.end(), [](const Link &x, const Link &y) {
        return std::pair(x.a, x.b) < std::pair(y.a, y.b);
    });
    return list;
}

QList<PortStatus> MeshState::ports(int id) const
{
    QList<PortStatus> list;
    const auto it = m_entries.constFind(id);
    if (it == m_entries.cend())
        return list;
    for (const Port &p : it->snapshot.ports) {
        PortStatus s;
        s.port = p;
        s.role = roleOf(p.name);
        s.device = deviceOf(p.name);
        s.rxRate = it->rxRate.value(p.name, -1);
        s.txRate = it->txRate.value(p.name, -1);
        list.append(s);
    }
    return list;
}

QList<Subscription> MeshState::subscriptions(int id) const
{
    const auto it = m_entries.constFind(id);
    return it == m_entries.cend() ? QList<Subscription>() : it->snapshot.subscriptions;
}

QList<NodeAddress> MeshState::addresses(int id) const
{
    const auto it = m_entries.constFind(id);
    return it == m_entries.cend() ? QList<NodeAddress>() : it->snapshot.addresses;
}
