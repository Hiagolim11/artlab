#include <QtTest>

#include "Lospec.h"

class TstLospec : public QObject
{
    Q_OBJECT
    const QString bad = QStringLiteral("O Lospec mandou uma paleta que o ArtLab não entendeu.");

private slots:
    void slugFromInput()
    {
        QCOMPARE(lospecSlug(QStringLiteral("pico-8")), QStringLiteral("pico-8"));
        QCOMPARE(lospecSlug(QStringLiteral(" PICO-8 ")), QStringLiteral("pico-8"));
        QCOMPARE(lospecSlug(QStringLiteral("https://lospec.com/palette-list/pico-8")), QStringLiteral("pico-8"));
        QCOMPARE(lospecSlug(QStringLiteral("lospec.com/palette-list/sweetie-16/")), QStringLiteral("sweetie-16"));
        QCOMPARE(lospecSlug(QStringLiteral("https://lospec.com/palette-list/pico-8.json")), QStringLiteral("pico-8"));
        QCOMPARE(lospecSlug(QStringLiteral("endesga 32")), QString());
        QCOMPARE(lospecSlug(QString()), QString());
        QCOMPARE(lospecSlug(QStringLiteral("../x")), QString());
    }

    void urlFromSlug()
    {
        QCOMPARE(lospecUrl(QStringLiteral("pico-8")), QUrl(QStringLiteral("https://lospec.com/palette-list/pico-8.json")));
        QCOMPARE(lospecUrl(QStringLiteral("pico-8"), QUrl(QStringLiteral("http://127.0.0.1:5000/p/"))),
                 QUrl(QStringLiteral("http://127.0.0.1:5000/p/pico-8.json")));
    }

    void parsesColors()
    {
        QString error;
        const auto p = parseLospecJson("{\"name\":\"PICO-8\",\"author\":\"\",\"colors\":[\"000000\",\"#1D2B53\"]}", &error);
        QVERIFY(p);
        QCOMPARE(p->name, QStringLiteral("PICO-8"));
        QCOMPARE(p->colors, (QList<QRgb>{0xff000000u, 0xff1d2b53u}));
    }

    void rejectsBadJson()
    {
        QString error;
        QVERIFY(!parseLospecJson("<html>", &error));
        QCOMPARE(error, bad);
        error.clear();
        QVERIFY(!parseLospecJson("{\"name\":\"x\",\"colors\":[]}", &error));
        QCOMPARE(error, bad);
        error.clear();
        QVERIFY(!parseLospecJson("{\"name\":\"x\",\"colors\":[\"ff00ff00\"]}", &error));
        QCOMPARE(error, bad);
        QStringList many;
        for (int i = 0; i < 257; ++i)
            many << QStringLiteral("\"%1\"").arg(i, 6, 16, QLatin1Char('0'));
        error.clear();
        QVERIFY(!parseLospecJson(QStringLiteral("{\"name\":\"x\",\"colors\":[%1]}").arg(many.join(',')).toUtf8(), &error));
        QCOMPARE(error, QStringLiteral("A paleta tem mais de 256 cores."));
    }
};

QTEST_MAIN(TstLospec)
#include "tst_lospec.moc"
