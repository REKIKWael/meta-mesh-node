#include "document.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>

namespace {

// Tableau JSON, ou tableau vide si le texte n'en est pas un
QJsonArray arrayOrEmpty(const QByteArray &text)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(text, &error);
    return error.error == QJsonParseError::NoError && doc.isArray() ? doc.array() : QJsonArray();
}

// Adresses de bat0 : la liste addr_info de « ip -j addr show dev bat0 », réduite
// aux champs utiles ; une entrée sans famille ni adresse est écartée
QJsonArray nodeAddresses(const QByteArray &text)
{
    QJsonArray result;
    for (const QJsonValue &link : arrayOrEmpty(text)) {
        for (const QJsonValue &value : link.toObject().value(u"addr_info").toArray()) {
            const QJsonObject info = value.toObject();
            const QString family = info.value(u"family").toString();
            const QString local = info.value(u"local").toString();
            if (family.isEmpty() || local.isEmpty())
                continue;
            result.append(QJsonObject{
                {QStringLiteral("family"), family},
                {QStringLiteral("local"), local},
                {QStringLiteral("prefixlen"), info.value(u"prefixlen").toInt()},
                {QStringLiteral("scope"), info.value(u"scope").toString()},
            });
        }
    }
    return result;
}

// Inventaire des équipements : une entrée garde son équipement, son port et
// ses adresses (des chaînes) ; une entrée sans équipement ou sans port est écartée
QJsonArray devices(const QByteArray &text)
{
    QJsonArray result;
    for (const QJsonValue &value : arrayOrEmpty(text)) {
        const QJsonObject entry = value.toObject();
        const QString device = entry.value(u"device").toString();
        const QString port = entry.value(u"port").toString();
        if (device.isEmpty() || port.isEmpty())
            continue;
        QJsonArray addresses;
        for (const QJsonValue &address : entry.value(u"addresses").toArray()) {
            if (address.isString())
                addresses.append(address);
        }
        result.append(QJsonObject{
            {QStringLiteral("device"), device},
            {QStringLiteral("port"), port},
            {QStringLiteral("addresses"), addresses},
        });
    }
    return result;
}

}   // namespace

QByteArray buildDocument(int id, const QString &name, const QByteArray &peersJson,
                         const QByteArray &devicesJson, const ToolOutputs &tools,
                         qint64 toolsAgeMs)
{
    QJsonObject root{
        {QStringLiteral("v"), 1},
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
    };

    // État de meshd : un objet, ou null (fichier absent, vide ou en cours d'écriture)
    QJsonParseError error;
    const QJsonDocument peers = QJsonDocument::fromJson(peersJson, &error);
    root.insert(u"meshd", error.error == QJsonParseError::NoError && peers.isObject()
                              ? QJsonValue(peers.object()) : QJsonValue(QJsonValue::Null));

    root.insert(u"addresses", nodeAddresses(tools.addresses));
    root.insert(u"devices", devices(devicesJson));
    root.insert(u"originators", arrayOrEmpty(tools.originators));

    // bridge -batch écrit un document par commande, chacun sur sa ligne
    const QList<QByteArray> lines = tools.bridge.split('\n');
    root.insert(u"vlans", arrayOrEmpty(lines.value(0)));
    root.insert(u"mdb", arrayOrEmpty(lines.value(1)));

    root.insert(u"ports", arrayOrEmpty(tools.ports));
    root.insert(u"tools_age_ms", toolsAgeMs);

    return QJsonDocument(root).toJson(QJsonDocument::Compact) + '\n';
}
