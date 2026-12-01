#include "identity.h"

#include <QFile>
#include <QTextStream>

bool Identity::load(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        *error = path + QStringLiteral(" : ") + file.errorString();
        return false;
    }

    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith(u"NODE_ID="))
            id = line.sliced(8).toInt();        // 0 si la valeur n'est pas un nombre
        else if (line.startsWith(u"NODE_NAME="))
            name = line.sliced(10);
    }

    if (id < 1 || id > 99 || name.isEmpty()) {
        *error = path + QStringLiteral(" : NODE_ID (1 à 99) ou NODE_NAME manquant");
        return false;
    }
    return true;
}
