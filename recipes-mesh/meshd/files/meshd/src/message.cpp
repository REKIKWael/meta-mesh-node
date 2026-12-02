#include "message.h"

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

QJsonObject Message::toJsonObject() const
{
    return QJsonObject {
        {QStringLiteral("v"), Version},
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("boot"), qint64(boot)},         // JSON ne connaît que des nombres
        {QStringLiteral("seq"), qint64(seq)},           // signés : conversion explicite
        {QStringLiteral("uptime"), uptime},
        {QStringLiteral("interval"), interval},
        {QStringLiteral("subnets"), QJsonArray::fromStringList(subnets)},
        {QStringLiteral("pos"), QJsonObject {
            {QStringLiteral("lat"), lat},
            {QStringLiteral("lon"), lon}}},
    };
}

QByteArray Message::toJson() const
{
    return QJsonDocument(toJsonObject()).toJson(QJsonDocument::Compact);
}

std::optional<Message> Message::fromJson(const QByteArray &data)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return std::nullopt;
    const QJsonObject o = doc.object();

    // Un champ absent ou du mauvais type donne la valeur par défaut (-1, "", ...),
    // refusée par les tests de limites ci-dessous
    Message m;
    m.id = o.value(u"id").toInt(-1);
    m.name = o.value(u"name").toString();
    const qint64 boot = o.value(u"boot").toInteger(-1);
    m.uptime = o.value(u"uptime").toInteger(-1);
    const qint64 seq = o.value(u"seq").toInteger(-1);
    m.interval = o.value(u"interval").toInt(-1);
    const QJsonObject pos = o.value(u"pos").toObject();
    m.lat = pos.value(u"lat").toDouble(999);
    m.lon = pos.value(u"lon").toDouble(999);

    if (o.value(u"v").toInt(-1) != Version
        || m.id < 1 || m.id > 99
        || m.name.isEmpty() || m.name.size() > 32
        || boot < 0 || boot > 0xFFFFFFFF
        || seq < 1
        || m.uptime < 0
        || m.interval < 1 || m.interval > 60
        || m.lat < -90 || m.lat > 90 || m.lon < -180 || m.lon > 180)
        return std::nullopt;
    m.boot = quint32(boot);
    m.seq = quint64(seq);

    // Chaque sous-réseau doit être une chaîne de la forme adresse/longueur
    const QJsonValue subnets = o.value(u"subnets");
    if (!subnets.isArray())
        return std::nullopt;
    for (const QJsonValue &subnet : subnets.toArray()) {
        if (QHostAddress::parseSubnet(subnet.toString()).first.isNull())
            return std::nullopt;
        m.subnets.append(subnet.toString());
    }
    return m;
}
