// meshview : écran de supervision du maillage, sur le PC.
//
// Interroge l'état de chaque nœud (mesh-statusd, port 4243 du nœud, redirigé
// par QEMU vers le port 2300 + numéro du nœud du PC) et l'affiche avec Qt Quick.

#include "supervisor.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

#include <optional>

namespace {

// « 1=127.0.0.1:2301,2=127.0.0.1:2302 » ; vide : nœuds 1 à 5 du banc de test
std::optional<QList<Supervisor::Endpoint>> parseEndpoints(const QString &text)
{
    QList<Supervisor::Endpoint> list;
    if (text.isEmpty()) {
        for (int id = 1; id <= 5; ++id)
            list.append({id, QStringLiteral("127.0.0.1"), quint16(2300 + id)});
        return list;
    }
    for (const QString &item : text.split(u',', Qt::SkipEmptyParts)) {
        const qsizetype eq = item.indexOf(u'=');
        const qsizetype colon = item.lastIndexOf(u':');
        bool okId = false, okPort = false;
        const int id = item.left(eq).toInt(&okId);
        const uint port = item.sliced(colon + 1).toUInt(&okPort);
        if (eq < 1 || colon < eq + 2 || !okId || !okPort || id < 1 || port == 0 || port > 65535)
            return std::nullopt;
        list.append({id, item.sliced(eq + 1, colon - eq - 1), quint16(port)});
    }
    return list;
}

}   // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meshview"));
    QGuiApplication::setApplicationVersion(QStringLiteral(MESHVIEW_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Écran de supervision du maillage"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption nodesOpt(QStringLiteral("nodes"),
        QStringLiteral("Nœuds à interroger : « id=hôte:port,… » (par défaut 1 à 5, 127.0.0.1:2300 + id)."),
        QStringLiteral("liste"));
    const QCommandLineOption intervalOpt(QStringLiteral("interval"),
        QStringLiteral("Période d'interrogation, en secondes."), QStringLiteral("s"), QStringLiteral("2"));
    const QCommandLineOption captureOpt(QStringLiteral("capture"),
        QStringLiteral("Enregistrer une image de la fenêtre, puis quitter (documentation)."),
        QStringLiteral("fichier.png"));
    const QCommandLineOption delayOpt(QStringLiteral("capture-delay"),
        QStringLiteral("Délai avant la capture, en secondes."), QStringLiteral("s"), QStringLiteral("8"));
    const QCommandLineOption tabOpt(QStringLiteral("tab"),
        QStringLiteral("Onglet affiché au démarrage (0 : le premier)."), QStringLiteral("n"), QStringLiteral("0"));
    const QCommandLineOption nodeOpt(QStringLiteral("node"),
        QStringLiteral("Nœud sélectionné au démarrage."), QStringLiteral("id"), QStringLiteral("1"));
    parser.addOptions({nodesOpt, intervalOpt, captureOpt, delayOpt, tabOpt, nodeOpt});
    parser.process(app);

    const auto endpoints = parseEndpoints(parser.value(nodesOpt));
    const double interval = parser.value(intervalOpt).toDouble();
    if (!endpoints || interval < 0.5) {
        qCritical("options invalides : --nodes id=hôte:port,… et --interval 0,5 s au moins");
        return 2;
    }

    QQuickStyle::setStyle(QStringLiteral("Fusion"));
    Supervisor supervisor(*endpoints, int(interval * 1000));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("supervisor"), &supervisor);
    engine.rootContext()->setContextProperty(QStringLiteral("initialTab"), parser.value(tabOpt).toInt());
    engine.rootContext()->setContextProperty(QStringLiteral("initialNode"), parser.value(nodeOpt).toInt());
    // Qt 6.4 : chargement par le chemin de ressource (loadFromModule arrive en 6.5)
    engine.load(QUrl(QStringLiteral("qrc:/MeshView/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (parser.isSet(captureOpt)) {
        const QString file = parser.value(captureOpt);
        QTimer::singleShot(int(parser.value(delayOpt).toDouble() * 1000), &app, [&engine, file] {
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            const bool ok = window && window->grabWindow().save(file);
            if (ok)
                qInfo("capture : %s", qPrintable(file));
            else
                qCritical("capture impossible : %s", qPrintable(file));
            QCoreApplication::exit(ok ? 0 : 1);
        });
    }
    return app.exec();
}
