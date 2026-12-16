#include <QtTest>

#include <QTemporaryDir>

#include <algorithm>

#include "Import.h"
#include "Palette.h"
#include "Sprite.h"

class TstImport : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    const QRgb red = qRgba(255, 0, 0, 255);
    const QRgb green = qRgba(0, 255, 0, 255);
    const QRgb blue = qRgba(0, 0, 255, 255);

    QString writePng(const QString& name, const QImage& img)
    {
        const QString path = dir.filePath(name);
        if (!img.save(path, "PNG"))
            return {};
        return path;
    }
    QImage solid(QSize size, QRgb c)
    {
        QImage img(size, QImage::Format_ARGB32);
        img.fill(c);
        return img;
    }

private slots:
    void sequenceOverBudgetRefused()
    {
        const QStringList paths{writePng(QStringLiteral("b1.png"), solid(QSize(4, 4), red)),
                                writePng(QStringLiteral("b2.png"), solid(QSize(4, 4), red)),
                                writePng(QStringLiteral("b3.png"), solid(QSize(4, 4), red))};
        QString error;
        QVERIFY(!importPngSequence(paths, &error, 47));
        QCOMPARE(error, QStringLiteral("A sequência é grande demais para importar (3 quadros de 4×4 px)."));
        auto s = importPngSequence(paths, &error, 48);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->frameCount(), 3);
    }

    void slicedFrameCountDropsTrailingEmpty()
    {
        QImage sheet(64, 16, QImage::Format_ARGB32);
        sheet.fill(Qt::transparent);
        sheet.setPixel(20, 5, red); // célula 1 de 4; 2 e 3 vazias
        SliceOptions o;
        QCOMPARE(slicedFrameCount(sheet, o), 2);
        o.dropEmptyAtEnd = false;
        QCOMPARE(slicedFrameCount(sheet, o), 4);
        o.dropEmptyAtEnd = true;
        sheet.fill(Qt::transparent);
        QCOMPARE(slicedFrameCount(sheet, o), 1); // tudo vazio: fica um quadro
        o.cellWidth = 100;
        QCOMPARE(slicedFrameCount(sheet, o), 0);
        const QString path = writePng(QStringLiteral("cont.png"), sheet);
        QString error;
        o.cellWidth = 16;
        sheet.setPixel(20, 5, red);
        QVERIFY(sheet.save(path));
        auto sprite = importSpritesheet(path, o, &error);
        QVERIFY2(sprite, qPrintable(error));
        QCOMPARE(sprite->frameCount(), slicedFrameCount(sheet, o));
    }

    void loadImportImageReadsAndChecks()
    {
        QString error;
        const QImage image = loadImportImage(writePng(QStringLiteral("li.png"), solid(QSize(3, 2), qRgb(9, 8, 7))), &error);
        QCOMPARE(image.size(), QSize(3, 2));
        QCOMPARE(image.format(), QImage::Format_ARGB32);
        QCOMPARE(image.pixel(1, 1), qRgb(9, 8, 7));
        QVERIFY(loadImportImage(writePng(QStringLiteral("grande.png"), solid(QSize(2049, 1), qRgb(1, 1, 1))), &error)
                    .isNull());
        QVERIFY(error.contains(QStringLiteral("2048")));
        QVERIFY(loadImportImage(dir.filePath(QStringLiteral("nao-existe.png")), &error).isNull());
        QVERIFY(error.contains(QStringLiteral("nao-existe.png")));
    }

    void naturalOrder()
    {
        QStringList names{"f10", "f2", "F1", "f1b"};
        std::sort(names.begin(), names.end(), naturalLess);
        QCOMPARE(names, (QStringList{"F1", "f1b", "f2", "f10"}));
        QVERIFY(naturalLess(QStringLiteral("a_2.png"), QStringLiteral("a_10.png")));
        QVERIFY(!naturalLess(QStringLiteral("a_10.png"), QStringLiteral("a_2.png")));
        QVERIFY(naturalLess(QStringLiteral("a_02.png"), QStringLiteral("a_3.png")));
    }

    void pngBecomesSprite()
    {
        QImage img = solid(QSize(5, 3), 0);
        img.setPixel(4, 2, red);
        QString error;
        auto s = importPng(writePng(QStringLiteral("um.png"), img), &error);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->size(), QSize(5, 3));
        QCOMPARE(s->layerCount(), 1);
        QCOMPARE(s->frameCount(), 1);
        QCOMPARE(s->frame(0).durationMs, 100);
        QCOMPARE(s->cel(0, 0).pixel(4, 2), red);
        QCOMPARE(s->cel(0, 0).format(), QImage::Format_ARGB32);
        QCOMPARE(s->palette().colors(), Palette::defaultPalette().colors());
    }

    void transparentPngGivesNullCel()
    {
        QString error;
        auto s = importPng(writePng(QStringLiteral("vazio.png"), solid(QSize(4, 4), 0)), &error);
        QVERIFY2(s, qPrintable(error));
        QVERIFY(s->cel(0, 0).isNull());
    }

    void notAnImageFails()
    {
        const QString path = dir.filePath(QStringLiteral("texto.png"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("isto não é uma imagem");
        f.close();
        QString error;
        QVERIFY(!importPng(path, &error));
        QVERIFY2(error.contains(QStringLiteral("texto.png")), qPrintable(error));
        error.clear();
        QVERIFY(!importPng(dir.filePath(QStringLiteral("nao-existe.png")), &error));
        QVERIFY(!error.isEmpty());
    }

    void tooLargeFails()
    {
        QString error;
        QVERIFY(!importPng(writePng(QStringLiteral("largo.png"), solid(QSize(2049, 1), red)), &error));
        QVERIFY2(error.contains(QStringLiteral("2048×2048")), qPrintable(error));
    }

    void sequenceSortsNaturally()
    {
        const QStringList paths{writePng(QStringLiteral("f_10.png"), solid(QSize(4, 4), blue)),
                                writePng(QStringLiteral("f_2.png"), solid(QSize(4, 4), green)),
                                writePng(QStringLiteral("f_1.png"), solid(QSize(4, 4), red))};
        QString error;
        auto s = importPngSequence(paths, &error);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->frameCount(), 3);
        QCOMPARE(s->layerCount(), 1);
        QCOMPARE(s->cel(0, 0).pixel(0, 0), red);
        QCOMPARE(s->cel(0, 1).pixel(0, 0), green);
        QCOMPARE(s->cel(0, 2).pixel(0, 0), blue);
        for (int f = 0; f < 3; ++f)
            QCOMPARE(s->frame(f).durationMs, 100);
    }

    void sequenceSizeMismatchFails()
    {
        const QStringList paths{writePng(QStringLiteral("g_1.png"), solid(QSize(4, 4), red)),
                                writePng(QStringLiteral("g_2.png"), solid(QSize(5, 4), red))};
        QString error;
        QVERIFY(!importPngSequence(paths, &error));
        QVERIFY2(error.contains(QStringLiteral("g_2.png")), qPrintable(error));
    }

    void emptySequenceFails()
    {
        QString error;
        QVERIFY(!importPngSequence({}, &error));
        QCOMPARE(error, QStringLiteral("Nenhuma imagem escolhida."));
    }

    void sliceCountFormula()
    {
        SliceOptions o;
        QCOMPARE(sliceCount(QSize(64, 32), o), 8);
        o.margin = 1;
        o.spacing = 2;
        QCOMPARE(sliceCount(QSize(72, 36), o), 8); // 1+4·16+3·2+1 = 72: 4 colunas × 2 linhas
        QCOMPARE(sliceCount(QSize(71, 36), o), 6); // 3 colunas
        o = SliceOptions{};
        o.cellWidth = 100;
        QCOMPARE(sliceCount(QSize(64, 32), o), 0);
        o.cellWidth = 0;
        QCOMPARE(sliceCount(QSize(64, 32), o), 0);
    }

    void spritesheetSlices()
    {
        QImage sheet = solid(QSize(48, 16), 0);
        const QRgb colors[3] = {red, green, blue};
        for (int i = 0; i < 3; ++i)
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x)
                    sheet.setPixel(i * 16 + x, y, colors[i]);
        QString error;
        auto s = importSpritesheet(writePng(QStringLiteral("folha.png"), sheet), SliceOptions{}, &error);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->size(), QSize(16, 16));
        QCOMPARE(s->frameCount(), 3);
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(s->cel(0, i).pixel(0, 0), colors[i]);
            QCOMPARE(s->cel(0, i).pixel(15, 15), colors[i]);
        }
    }

    void spritesheetWithMarginAndSpacing()
    {
        // margem 1 e espaçamento 2, células 2×2: colunas em x = 1 e 5.
        QImage sheet = solid(QSize(8, 4), qRgba(9, 9, 9, 255));
        for (int y = 1; y < 3; ++y) {
            sheet.setPixel(1, y, red);
            sheet.setPixel(2, y, red);
            sheet.setPixel(5, y, green);
            sheet.setPixel(6, y, green);
        }
        SliceOptions o;
        o.cellWidth = 2;
        o.cellHeight = 2;
        o.margin = 1;
        o.spacing = 2;
        QString error;
        auto s = importSpritesheet(writePng(QStringLiteral("margem.png"), sheet), o, &error);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->frameCount(), 2);
        QCOMPARE(s->cel(0, 0).pixel(1, 1), red);
        QCOMPARE(s->cel(0, 1).pixel(0, 0), green);
    }

    void spritesheetDropsEmptyTail()
    {
        QImage sheet = solid(QSize(32, 8), 0);
        for (int i = 0; i < 3; ++i)
            sheet.setPixel(i * 8, 0, red);
        const QString path = writePng(QStringLiteral("cauda.png"), sheet);
        SliceOptions o;
        o.cellWidth = 8;
        o.cellHeight = 8;
        QString error;
        auto s = importSpritesheet(path, o, &error);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->frameCount(), 3);
        o.dropEmptyAtEnd = false;
        s = importSpritesheet(path, o, &error);
        QCOMPARE(s->frameCount(), 4);
        QVERIFY(s->cel(0, 3).isNull());
    }

    void spritesheetCellTooBigFails()
    {
        SliceOptions o;
        o.cellWidth = 32;
        o.cellHeight = 32;
        QString error;
        QVERIFY(!importSpritesheet(writePng(QStringLiteral("pequena.png"), solid(QSize(16, 16), red)), o, &error));
        QCOMPARE(error, QStringLiteral("Nenhum quadro cabe na imagem com esse tamanho de célula."));
    }
};

QTEST_MAIN(TstImport)
#include "tst_import.moc"
