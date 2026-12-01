// meshd : démon du nœud de maillage (étape 4).
// Version 0.1 : squelette. Vérifie la chaîne de compilation (C++20, Qt 6),
// affiche les versions et le nom du nœud, puis s'arrête.

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QSysInfo>
#include <QTextStream>
#include <QtGlobal>

// Garde-fou : refuse de compiler si le compilateur n'est pas en C++20
static_assert(__cplusplus >= 202002L, "meshd se compile en C++20");

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meshd"));
    QCoreApplication::setApplicationVersion(QStringLiteral(MESHD_VERSION));

    // Options standard : --help et --version
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Démon du nœud de maillage"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    QTextStream out(stdout);
    out << "meshd " << MESHD_VERSION << " sur " << QSysInfo::machineHostName() << '\n'
        << "  Qt " << qVersion() << " (compilé avec " << QT_VERSION_STR << ")\n"
        << "  C++ " << __cplusplus << '\n';
    return 0;
}
