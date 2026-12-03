#include "identity.h"

#include <QFile>
#include <QList>

Identity Identity::fromEnvText(const QByteArray &text)
{
    Identity identity;
    const QList<QByteArray> lines = text.split('\n');
    for (const QByteArray &raw : lines) {
        const QByteArray line = raw.trimmed();
        if (line.startsWith("NODE_ID=")) {
            bool ok = false;
            const int id = line.mid(8).toInt(&ok);
            if (ok && id >= 1 && id <= 99)
                identity.id = id;
        } else if (line.startsWith("NODE_NAME=") && line.size() > 10) {
            identity.name = QString::fromUtf8(line.mid(10));
        }
    }
    return identity;
}

Identity Identity::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return Identity();
    return fromEnvText(file.read(4096));
}
