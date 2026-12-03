#include "toolcache.h"

#include <QTest>

// Quand relancer les outils : temps simulé, en ms
class TstToolCache : public QObject
{
    Q_OBJECT
private slots:
    void emptyIsStale()
    {
        const ToolCache cache(5000);
        QVERIFY(!cache.hasData());
        QVERIFY(cache.isStale(0));
        QCOMPARE(cache.ageMs(1234), -1);
    }

    void freshThenStale()
    {
        ToolCache cache(5000);
        ToolOutputs outputs;
        outputs.ports = "[]";
        cache.store(outputs, 10000);
        QVERIFY(cache.hasData());
        QVERIFY(!cache.isStale(10000));
        QVERIFY(!cache.isStale(14999));
        QVERIFY(cache.isStale(15000));          // 5 s pile : on relance
        QCOMPARE(cache.ageMs(12500), 2500);
        QCOMPARE(cache.outputs().ports, QByteArray("[]"));
    }

    void storeResetsAge()
    {
        ToolCache cache(5000);
        cache.store({}, 0);
        QVERIFY(cache.isStale(6000));
        cache.store({}, 6000);
        QVERIFY(!cache.isStale(6000));
        QCOMPARE(cache.ageMs(7000), 1000);
    }

    void zeroMaxAgeAlwaysStale()
    {
        ToolCache cache(0);
        cache.store({}, 100);
        QVERIFY(cache.isStale(100));
    }
};

QTEST_GUILESS_MAIN(TstToolCache)
#include "tst_toolcache.moc"
