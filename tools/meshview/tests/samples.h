#pragma once

#include <QByteArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>

// Documents réels relevés sur les 4 nœuds (deux tours), dans l'ordre du fichier
struct Sample {
    int round;
    double time;            // secondes (heure du PC)
    QJsonObject doc;
};

inline QList<Sample> loadSamples()
{
    QList<Sample> list;
    QFile file(QStringLiteral(TEST_DATA_DIR "/echantillons.jsonl"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("échantillons introuvables : %s", qPrintable(file.fileName()));
    while (!file.atEnd()) {
        const QByteArray line = file.readLine().trimmed();
        if (line.isEmpty())
            continue;
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        list.append({o.value(u"tour").toInt(), o.value(u"t").toDouble(), o.value(u"doc").toObject()});
    }
    return list;
}

inline QByteArray toBytes(const QJsonObject &o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}
