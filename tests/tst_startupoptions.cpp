#include "StartupOptions.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

class TstStartupOptions : public QObject
{
    Q_OBJECT

private slots:
    void noArguments()
    {
        const StartupOptions o = parseStartupOptions({QStringLiteral("artlab")});
        QVERIFY(o.file.isEmpty());
        QVERIFY(!o.smokeTest);
    }

    void fileArgument()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("a.pxa"));
        QCOMPARE(parseStartupOptions({QStringLiteral("artlab"), path}).file, path);
    }

    void relativeBecomesAbsolute()
    {
        const StartupOptions o = parseStartupOptions({QStringLiteral("artlab"), QStringLiteral("a.pxa")});
        QCOMPARE(o.file, QDir::current().absoluteFilePath(QStringLiteral("a.pxa")));
    }

    void spacesAndAccents()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("João Silva/herói.pxa"));
        QCOMPARE(parseStartupOptions({QStringLiteral("artlab"), path}).file, path);
    }

    void smokeTestFlag()
    {
        const StartupOptions o =
            parseStartupOptions({QStringLiteral("artlab"), QStringLiteral("--smoke-test"), QStringLiteral("a.pxa")});
        QVERIFY(o.smokeTest);
        QCOMPARE(o.file, QDir::current().absoluteFilePath(QStringLiteral("a.pxa")));
    }

    void unknownOptionsIgnored()
    {
        const StartupOptions o = parseStartupOptions({QStringLiteral("artlab"), QStringLiteral("--qualquer"),
                                                      QStringLiteral("-x"), QStringLiteral("a.pxa")});
        QVERIFY(!o.smokeTest);
        QCOMPARE(o.file, QDir::current().absoluteFilePath(QStringLiteral("a.pxa")));
    }
};

QTEST_GUILESS_MAIN(TstStartupOptions)
#include "tst_startupoptions.moc"
