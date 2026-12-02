// Tests de Config : lecture de /etc/meshd.conf, valeurs par défaut, erreurs précises
#include "config.h"

#include <QTemporaryFile>
#include <QTest>

class TstConfig : public QObject
{
    Q_OBJECT

private slots:
    void emptyFileKeepsDefaults();
    void validFile();
    void errors_data();
    void errors();
    void missingFile();

private:
    // Écrit le texte dans un fichier temporaire, puis le lit avec Config::load
    bool load(const QByteArray &text, Config *config, QString *error);
};

bool TstConfig::load(const QByteArray &text, Config *config, QString *error)
{
    QTemporaryFile file;                // supprimé à la fin de la fonction
    if (!file.open() || file.write(text) != text.size() || !file.flush())
        return false;
    return config->load(file.fileName(), error);
}

void TstConfig::emptyFileKeepsDefaults()
{
    Config config;
    QString error;
    QVERIFY(load("# seulement un commentaire\n\n", &config, &error));
    QCOMPARE(config.interface, QStringLiteral("bat0"));
    QCOMPARE(config.port, quint16(4242));
    QCOMPARE(config.intervalMs, 2000);
}

void TstConfig::validFile()
{
    Config config;
    QString error;
    QVERIFY2(load("# commentaire\n"
                  "interface = mesh0\n"
                  "   port=5000   \n"               // espaces autour : acceptés
                  "\n"
                  "interval = 10\n", &config, &error), qPrintable(error));
    QCOMPARE(config.interface, QStringLiteral("mesh0"));
    QCOMPARE(config.port, quint16(5000));
    QCOMPARE(config.intervalMs, 10000);
}

// Chaque fichier invalide doit être refusé avec la bonne ligne et la bonne cause
void TstConfig::errors_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::addColumn<QString>("expected");      // morceau attendu dans le message d'erreur

    QTest::newRow("clé inconnue") << QByteArray("port = 4242\nintervalle = 2\n") << "ligne 2 : clé inconnue : intervalle";
    QTest::newRow("= manquant") << QByteArray("interface bat0\n") << "ligne 1 : « = » manquant";
    QTest::newRow("interface vide") << QByteArray("interface =\n") << "interface vide";
    QTest::newRow("port 0") << QByteArray("port = 0\n") << "port invalide : 0";
    QTest::newRow("port 65536") << QByteArray("port = 65536\n") << "port invalide : 65536";
    QTest::newRow("port texte") << QByteArray("port = abc\n") << "port invalide : abc";
    QTest::newRow("intervalle 0") << QByteArray("interval = 0\n") << "intervalle invalide : 0";
    QTest::newRow("intervalle 61") << QByteArray("interval = 61\n") << "intervalle invalide : 61";
}

void TstConfig::errors()
{
    QFETCH(QByteArray, text);
    QFETCH(QString, expected);
    Config config;
    QString error;
    QVERIFY(!load(text, &config, &error));
    QVERIFY2(error.contains(expected), qPrintable(error));
}

void TstConfig::missingFile()
{
    Config config;
    QString error;
    QVERIFY(!config.load(QStringLiteral("/nexiste/pas/meshd.conf"), &error));
    QVERIFY2(error.startsWith(QStringLiteral("/nexiste/pas/meshd.conf : ")), qPrintable(error));
}

QTEST_GUILESS_MAIN(TstConfig)
#include "tst_config.moc"
