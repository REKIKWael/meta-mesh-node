#include "config.h"

#include <QFile>
#include <QTextStream>

bool Config::load(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        *error = path + QStringLiteral(" : ") + file.errorString();
        return false;
    }

    QTextStream in(&file);
    int lineNo = 0;
    // Remplit *error avec le fichier et la ligne, puis renvoie false
    auto fail = [&](const QString &why) {
        *error = QStringLiteral("%1, ligne %2 : %3").arg(path).arg(lineNo).arg(why);
        return false;
    };

    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        ++lineNo;
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;                                   // ligne vide ou commentaire

        const qsizetype eq = line.indexOf(u'=');
        if (eq < 0)
            return fail(QStringLiteral("« = » manquant"));
        const QString key = line.first(eq).trimmed();
        const QString value = line.sliced(eq + 1).trimmed();
        bool ok = false;

        if (key == u"interface") {
            if (value.isEmpty())
                return fail(QStringLiteral("interface vide"));
            interface = value;
        } else if (key == u"port") {
            const uint v = value.toUInt(&ok);
            if (!ok || v < 1 || v > 65535)
                return fail(QStringLiteral("port invalide : %1 (1 à 65535)").arg(value));
            port = quint16(v);
        } else if (key == u"interval") {
            const int v = value.toInt(&ok);
            if (!ok || v < 1 || v > 60)
                return fail(QStringLiteral("intervalle invalide : %1 (1 à 60 s)").arg(value));
            intervalMs = v * 1000;
        } else {
            // Une faute de frappe ne doit pas passer inaperçue
            return fail(QStringLiteral("clé inconnue : %1").arg(key));
        }
    }
    return true;
}
