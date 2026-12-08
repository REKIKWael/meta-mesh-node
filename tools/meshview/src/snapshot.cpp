#include "snapshot.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <tuple>

int nodeIdFromMac(QStringView mac)
{
    // 02:00:00:00:NN:VV : 17 caractères, 6 octets séparés par « : »
    if (mac.size() != 17 || !mac.startsWith(u"02:00:00:00:"))
        return 0;
    bool ok = false;
    const int id = mac.sliced(12, 2).toInt(&ok, 16);
    return ok ? id : 0;
}

namespace {

PeerView readPeer(const QJsonObject &o)
{
    PeerView p;
    p.id = o.value(u"id").toInt();
    p.name = o.value(u"name").toString();
    p.up = o.value(u"state").toString() == u"up";
    const QJsonObject pos = o.value(u"pos").toObject();
    p.hasPosition = pos.contains(u"lat") && pos.contains(u"lon");
    p.lat = pos.value(u"lat").toDouble();
    p.lon = pos.value(u"lon").toDouble();
    p.boot = quint32(o.value(u"boot").toInteger());
    p.uptime = o.value(u"uptime").toInteger();
    p.missed = o.value(u"missed").toInteger();
    p.lastSeen = QDateTime::fromString(o.value(u"last_seen").toString(), Qt::ISODateWithMs);
    return p;
}

// Voisins directs : dans la table des originators, l'entrée d'un nœud atteint
// par ce même nœud (orig_address et neigh_address du même nœud)
QList<Neighbor> readNeighbors(const QJsonArray &originators)
{
    QHash<int, Neighbor> byId;
    for (const QJsonValue &v : originators) {
        const QJsonObject o = v.toObject();
        const int orig = nodeIdFromMac(o.value(u"orig_address").toString());
        const int neigh = nodeIdFromMac(o.value(u"neigh_address").toString());
        if (orig == 0 || orig != neigh)
            continue;
        const int tq = o.value(u"tq").toInt();
        if (!byId.contains(orig) || tq > byId[orig].tq)
            byId[orig] = Neighbor{orig, o.value(u"hard_ifname").toString(), tq};
    }
    QList<Neighbor> list = byId.values();
    std::sort(list.begin(), list.end(), [](const Neighbor &a, const Neighbor &b) { return a.id < b.id; });
    return list;
}

QList<Port> readPorts(const QJsonArray &ports, const QJsonArray &vlans)
{
    // VLAN de chaque port, d'après « bridge vlan show »
    QHash<QString, QJsonArray> vlansByPort;
    for (const QJsonValue &v : vlans) {
        const QJsonObject o = v.toObject();
        vlansByPort.insert(o.value(u"ifname").toString(), o.value(u"vlans").toArray());
    }

    QList<Port> list;
    for (const QJsonValue &v : ports) {
        const QJsonObject o = v.toObject();
        Port p;
        p.name = o.value(u"ifname").toString();
        p.up = o.value(u"operstate").toString() == u"UP";
        const QJsonObject stats = o.value(u"stats64").toObject();
        p.rxBytes = quint64(stats.value(u"rx").toObject().value(u"bytes").toInteger());
        p.txBytes = quint64(stats.value(u"tx").toObject().value(u"bytes").toInteger());
        for (const QJsonValue &vv : vlansByPort.value(p.name)) {
            const QJsonObject vo = vv.toObject();
            const int vid = vo.value(u"vlan").toInt();
            p.vlans.append(vid);
            if (vo.value(u"flags").toArray().contains(QJsonValue(QStringLiteral("PVID"))))
                p.pvid = vid;
        }
        list.append(p);
    }
    std::sort(list.begin(), list.end(), [](const Port &a, const Port &b) { return a.name < b.name; });
    return list;
}

QList<Subscription> readSubscriptions(const QJsonArray &mdb)
{
    QList<Subscription> list;
    for (const QJsonValue &v : mdb) {
        for (const QJsonValue &e : v.toObject().value(u"mdb").toArray()) {
            const QJsonObject o = e.toObject();
            list.append({o.value(u"grp").toString(), o.value(u"port").toString(), o.value(u"vid").toInt()});
        }
    }
    std::sort(list.begin(), list.end(), [](const Subscription &a, const Subscription &b) {
        return std::tie(a.group, a.port) < std::tie(b.group, b.port);
    });
    return list;
}

}   // namespace

QList<NodeAddress> readAddresses(const QJsonArray &addresses)
{
    QList<NodeAddress> list;
    for (const QJsonValue &v : addresses) {
        const QJsonObject o = v.toObject();
        NodeAddress a;
        a.family = o.value(u"family").toString();
        a.local = o.value(u"local").toString();
        a.prefixLength = o.value(u"prefixlen").toInt();
        a.scope = o.value(u"scope").toString();
        if (!a.family.isEmpty() && !a.local.isEmpty())
            list.append(a);
    }
    return list;
}

// Inventaire des équipements : les adresses de chacun vont au port qui le relie
void applyInventory(QList<Port> &ports, const QJsonArray &devices)
{
    for (const QJsonValue &v : devices) {
        const QJsonObject o = v.toObject();
        const QString port = o.value(u"port").toString();
        for (Port &p : ports) {
            if (p.name != port)
                continue;
            p.addresses.clear();
            for (const QJsonValue &a : o.value(u"addresses").toArray()) {
                if (a.isString())
                    p.addresses.append(a.toString());
            }
        }
    }
}

std::optional<NodeSnapshot> NodeSnapshot::fromJson(const QByteArray &json, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        *error = QStringLiteral("document illisible : ") + parseError.errorString();
        return std::nullopt;
    }
    const QJsonObject root = doc.object();
    if (root.value(u"v").toInt() != 1) {
        *error = QStringLiteral("version de document inconnue");
        return std::nullopt;
    }

    NodeSnapshot s;
    s.id = root.value(u"id").toInt();
    s.name = root.value(u"name").toString();
    s.toolsAgeMs = root.value(u"tools_age_ms").toInteger(-1);

    const QJsonValue meshd = root.value(u"meshd");
    s.meshdAvailable = meshd.isObject();
    if (s.meshdAvailable) {
        const QJsonObject m = meshd.toObject();
        if (s.id == 0)                              // identité absente : celle de meshd
            s.id = m.value(u"id").toInt();
        if (s.name.isEmpty() || s.name == u"inconnu")
            s.name = m.value(u"name").toString();
        for (const QJsonValue &v : m.value(u"peers").toArray())
            s.peers.append(readPeer(v.toObject()));
    }
    if (s.id < 1) {
        *error = QStringLiteral("numéro de nœud absent");
        return std::nullopt;
    }

    s.neighbors = readNeighbors(root.value(u"originators").toArray());
    s.addresses = readAddresses(root.value(u"addresses").toArray());
    s.ports = readPorts(root.value(u"ports").toArray(), root.value(u"vlans").toArray());
    applyInventory(s.ports, root.value(u"devices").toArray());
    s.subscriptions = readSubscriptions(root.value(u"mdb").toArray());
    return s;
}
