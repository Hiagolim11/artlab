#include <QtTest>

#include <QTemporaryDir>

#include "PaletteFiles.h"

class TstPaletteFiles : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    const QList<QRgb> three{qRgb(255, 0, 0), qRgb(0, 255, 0), qRgb(0, 0, 255)};

    QString writeText(const QString& name, const QByteArray& text)
    {
        const QString path = dir.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return {};
        f.write(text);
        return path;
    }
    QByteArray readText(const QString& path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

private slots:
    void gplRoundTrip()
    {
        const QString path = dir.filePath(QStringLiteral("p.gpl"));
        QString error;
        QVERIFY2(savePaletteFile(three, path, &error), qPrintable(error));
        QVERIFY(readText(path).startsWith("GIMP Palette\n"));
        QCOMPARE(loadPaletteFile(path, &error), three);
    }

    void hexRoundTrip()
    {
        const QString path = dir.filePath(QStringLiteral("p.hex"));
        QString error;
        QVERIFY2(savePaletteFile(three, path, &error), qPrintable(error));
        QCOMPARE(readText(path), QByteArray("ff0000\n00ff00\n0000ff\n"));
        QCOMPARE(loadPaletteFile(path, &error), three);
    }

    void gplReadsGimpFile()
    {
        const QString path = writeText(QStringLiteral("gimp.gpl"),
                                       "GIMP Palette\r\nName: Teste\r\nColumns: 8\r\n#\r\n# comentário\r\n"
                                       "  0  10 200\tAzul escuro\r\n255 255 255 Branco\r\n\r\n");
        QString error;
        QCOMPARE(loadPaletteFile(path, &error), (QList<QRgb>{qRgb(0, 10, 200), qRgb(255, 255, 255)}));
    }

    void hexAcceptsHashAndCase()
    {
        const QString path = writeText(QStringLiteral("lospec.hex"), "#FF8800\n\n00aaff\n");
        QString error;
        QCOMPARE(loadPaletteFile(path, &error), (QList<QRgb>{qRgb(0xff, 0x88, 0x00), qRgb(0x00, 0xaa, 0xff)}));
    }

    void badLineReportsNumber()
    {
        QString error;
        QVERIFY(loadPaletteFile(writeText(QStringLiteral("ruim.hex"), "ff0000\nzzz\n"), &error).isEmpty());
        QVERIFY2(error.contains(QLatin1Char('2')), qPrintable(error));
        error.clear();
        QVERIFY(loadPaletteFile(writeText(QStringLiteral("ruim.gpl"), "GIMP Palette\n1 2\n"), &error).isEmpty());
        QVERIFY2(error.contains(QLatin1Char('2')), qPrintable(error));
        error.clear();
        QVERIFY(loadPaletteFile(writeText(QStringLiteral("fora.gpl"), "GIMP Palette\n300 0 0\n"), &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void notGplHeaderFails()
    {
        QString error;
        QVERIFY(loadPaletteFile(writeText(QStringLiteral("sem.gpl"), "1 2 3\n"), &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void emptyFileFails()
    {
        QString error;
        QVERIFY(loadPaletteFile(writeText(QStringLiteral("vazio.hex"), "\n\n"), &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void tooManyColorsFails()
    {
        QByteArray text;
        for (int i = 0; i < 257; ++i)
            text += QByteArray::number(i, 16).rightJustified(6, '0') + '\n';
        QString error;
        QVERIFY(loadPaletteFile(writeText(QStringLiteral("muitas.hex"), text), &error).isEmpty());
        QVERIFY2(error.contains(QStringLiteral("256")), qPrintable(error));
        QList<QRgb> many(257, qRgb(1, 2, 3));
        QVERIFY(!savePaletteFile(many, dir.filePath(QStringLiteral("muitas2.hex")), &error));
    }

    void unknownExtensionFails()
    {
        QString error;
        QVERIFY(loadPaletteFile(writeText(QStringLiteral("p.act"), "ff0000\n"), &error).isEmpty());
        QVERIFY(!error.isEmpty());
        error.clear();
        QVERIFY(!savePaletteFile(three, dir.filePath(QStringLiteral("p.act")), &error));
        QVERIFY(!error.isEmpty());
    }

    void missingFileFails()
    {
        QString error;
        QVERIFY(loadPaletteFile(dir.filePath(QStringLiteral("nao.gpl")), &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void alphaDroppedOnSave()
    {
        const QString path = dir.filePath(QStringLiteral("alfa.hex"));
        QString error;
        QVERIFY(savePaletteFile({qRgba(10, 20, 30, 0)}, path, &error));
        QCOMPARE(loadPaletteFile(path, &error), QList<QRgb>{qRgb(10, 20, 30)});
    }
};

QTEST_MAIN(TstPaletteFiles)
#include "tst_palettefiles.moc"
