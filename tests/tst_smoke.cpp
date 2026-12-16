#include <QtTest>

class TstSmoke : public QObject
{
    Q_OBJECT
private slots:
    void qtVersionIsAtLeast65() { QVERIFY(QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)); }
};

QTEST_MAIN(TstSmoke)
#include "tst_smoke.moc"
