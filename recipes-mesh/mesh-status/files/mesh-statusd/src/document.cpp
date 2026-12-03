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

}   // namespace

QByteArray buildDocument(int id, const QString &name, const QByteArray &peersJson,
                         const ToolOutputs &tools, qint64 toolsAgeMs)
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

    root.insert(u"originators", arrayOrEmpty(tools.originators));

    // bridge -batch écrit un document par commande, chacun sur sa ligne
    const QList<QByteArray> lines = tools.bridge.split('\n');
    root.insert(u"vlans", arrayOrEmpty(lines.value(0)));
    root.insert(u"mdb", arrayOrEmpty(lines.value(1)));

    root.insert(u"ports", arrayOrEmpty(tools.ports));
    root.insert(u"tools_age_ms", toolsAgeMs);

    return QJsonDocument(root).toJson(QJsonDocument::Compact) + '\n';
}
