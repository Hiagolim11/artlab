#include <QtTest>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "Export.h"
#include "Sprite.h"

#include <miniz.h>

class TstExport : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    std::unique_ptr<Sprite> s;
    const QRgb red = qRgba(255, 0, 0, 255);
    const QRgb green = qRgba(0, 255, 0, 255);
    const QRgb blue = qRgba(0, 0, 255, 255);
    const QRgb white = qRgba(255, 255, 255, 255);

    ExportOptions opts(int scale = 1, bool visibleOnly = true, int first = 0, int last = -1)
    {
        ExportOptions o;
        o.scale = scale;
        o.visibleOnly = visibleOnly;
        o.firstFrame = first;
        o.lastFrame = last;
        return o;
    }
    SheetOptions sheet(SheetLayout layout, int columns = 4, int spacing = 0)
    {
        SheetOptions o;
        o.layout = layout;
        o.columns = columns;
        o.spacing = spacing;
        return o;
    }

private slots:
    void resultSizeAndLimits()
    {
        auto s = Sprite::create(8, 8);
        while (s->frameCount() < 5)
            s->addFrame();
        ExportOptions o;
        o.scale = 2;
        QCOMPARE(exportResultSize(*s, ExportKind::Spritesheet, o, SheetOptions{}), QSize(80, 16));
        QCOMPARE(exportResultSize(*s, ExportKind::Gif, o, SheetOptions{}), QSize(16, 16));
        QCOMPARE(exportResultSize(*s, ExportKind::PngSequence, o, SheetOptions{}), QSize(16, 16));
        QVERIFY(exportSizeError(*s, ExportKind::Spritesheet, o, SheetOptions{}).isEmpty());

        auto big = Sprite::create(1024, 1024);
        o.scale = 8; // 8192×8192: exatamente o limite de uma imagem
        QVERIFY(exportSizeError(*big, ExportKind::PngSequence, o, SheetOptions{}).isEmpty());
        o.scale = 9;
        QCOMPARE(exportSizeError(*big, ExportKind::PngSequence, o, SheetOptions{}),
                 QStringLiteral("O resultado (9216×9216 px) é grande demais para exportar. "
                                "Use uma escala menor ou menos quadros."));
        // O GIF guarda todos os quadros: conta a soma.
        o.scale = 8;
        while (big->frameCount() < 5)
            big->addFrame();
        QVERIFY(exportSizeError(*big, ExportKind::PngSequence, o, SheetOptions{}).isEmpty());
        QVERIFY(!exportSizeError(*big, ExportKind::Gif, o, SheetOptions{}).isEmpty());
        o.lastFrame = 3; // 4 quadros de 2^26 = 2^28: cabe
        QVERIFY(exportSizeError(*big, ExportKind::Gif, o, SheetOptions{}).isEmpty());
    }

    void hugeExportRefusedWithoutWriting()
    {
        auto big = Sprite::create(1024, 1024);
        ExportOptions o;
        o.scale = 10;
        QString error;
        QVERIFY(!exportPngSequence(*big, dir.filePath(QStringLiteral("enorme.png")), o, &error));
        QVERIFY(error.contains(QStringLiteral("grande demais")));
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("enorme_000.png"))));
        error.clear();
        QVERIFY(!exportSpritesheet(*big, dir.filePath(QStringLiteral("enorme.png")), o, SheetOptions{}, &error));
        QVERIFY(error.contains(QStringLiteral("grande demais")));
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("enorme.png"))));
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("enorme.json"))));
        error.clear();
        QVERIFY(!exportGif(*big, dir.filePath(QStringLiteral("enorme.gif")), o, &error));
        QVERIFY(error.contains(QStringLiteral("grande demais")));
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("enorme.gif"))));
    }

    void init()
    {
        s = Sprite::create(4, 2);
        s->layer(0).name = QStringLiteral("A");
        s->addLayer(QStringLiteral("B"));
        s->layer(1).visible = false;
        s->frame(0).durationMs = 100;
        s->addFrame(200);
        s->addFrame(300);
        const QRgb colors[3] = {red, green, blue};
        for (int f = 0; f < 3; ++f) {
            s->ensureCel(0, f).setPixel(0, 0, colors[f]);
            s->ensureCel(1, f).setPixel(1, 0, white);
        }
    }

    void frameListClampsRange()
    {
        QCOMPARE(exportFrameList(*s, opts()), (QList<int>{0, 1, 2}));
        QCOMPARE(exportFrameList(*s, opts(1, true, 1, 1)), QList<int>{1});
        QCOMPARE(exportFrameList(*s, opts(1, true, 5, -1)), QList<int>{2});
        QCOMPARE(exportFrameList(*s, opts(1, true, 0, 99)), (QList<int>{0, 1, 2}));
        QCOMPARE(exportFrameList(*s, opts(1, true, 2, 0)), QList<int>{2});
        QCOMPARE(exportFrameList(*s, opts(1, true, -3, -1)), (QList<int>{0, 1, 2}));
    }

    void renderScalesNearest()
    {
        const QImage img = renderExportFrame(*s, 0, opts(3));
        QCOMPARE(img.size(), QSize(12, 6));
        QCOMPARE(img.format(), QImage::Format_ARGB32);
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 3; ++x)
                QCOMPARE(img.pixel(x, y), red);
        QCOMPARE(qAlpha(img.pixel(3, 0)), 0);
        QCOMPARE(renderExportFrame(*s, 0, opts(0)).size(), QSize(4, 2));
        QCOMPARE(renderExportFrame(*s, 0, opts(11)).size(), QSize(40, 20));
    }

    void hiddenLayersFollowOption()
    {
        QCOMPARE(qAlpha(renderExportFrame(*s, 1, opts(1, true)).pixel(1, 0)), 0);
        QCOMPARE(renderExportFrame(*s, 1, opts(1, false)).pixel(1, 0), white);
        QCOMPARE(renderExportFrame(*s, 1, opts(1, false)).pixel(0, 0), green);
    }

    void sheetRowColumnGrid()
    {
        QSize size;
        QList<QRect> rects = layoutSheet(3, QSize(4, 2), sheet(SheetLayout::Row), &size);
        QCOMPARE(size, QSize(12, 2));
        QCOMPARE(rects, (QList<QRect>{QRect(0, 0, 4, 2), QRect(4, 0, 4, 2), QRect(8, 0, 4, 2)}));
        rects = layoutSheet(3, QSize(4, 2), sheet(SheetLayout::Column), &size);
        QCOMPARE(size, QSize(4, 6));
        QCOMPARE(rects.at(2), QRect(0, 4, 4, 2));
        rects = layoutSheet(3, QSize(4, 2), sheet(SheetLayout::Grid, 2), &size);
        QCOMPARE(size, QSize(8, 4));
        QCOMPARE(rects.at(1), QRect(4, 0, 4, 2));
        QCOMPARE(rects.at(2), QRect(0, 2, 4, 2));
        rects = layoutSheet(3, QSize(4, 2), sheet(SheetLayout::Grid, 0), &size); // colunas limitadas a 1..count
        QCOMPARE(size, QSize(4, 6));
        rects = layoutSheet(3, QSize(4, 2), sheet(SheetLayout::Grid, 50), &size);
        QCOMPARE(size, QSize(12, 2));
    }

    void sheetSpacingBetweenCells()
    {
        QSize size;
        const QList<QRect> rects = layoutSheet(3, QSize(4, 2), sheet(SheetLayout::Row, 4, 2), &size);
        QCOMPARE(size, QSize(16, 2));
        QCOMPARE(rects.at(1).x(), 6);
        QCOMPARE(rects.at(2).x(), 12);
        QList<QRect> out;
        const QImage img = buildSpritesheet(*s, opts(), sheet(SheetLayout::Row, 4, 2), &out);
        QCOMPARE(img.size(), QSize(16, 2));
        QCOMPARE(img.pixel(6, 0), green);
        QCOMPARE(qAlpha(img.pixel(4, 0)), 0); // espaçamento transparente
    }

    void jsonHasRectsAndDurations()
    {
        QList<QRect> rects;
        const QImage img = buildSpritesheet(*s, opts(2), sheet(SheetLayout::Row), &rects);
        QCOMPARE(img.size(), QSize(24, 4));
        const QByteArray json = spritesheetJson(*s, opts(2), rects, QStringLiteral("heroi.png"), img.size());
        const QJsonObject root = QJsonDocument::fromJson(json).object();
        const QJsonArray frames = root.value("frames").toArray();
        QCOMPARE(frames.size(), 3);
        const QJsonObject f1 = frames.at(1).toObject();
        QCOMPARE(f1.value("filename").toString(), QStringLiteral("heroi_001"));
        const QJsonObject r = f1.value("frame").toObject();
        QCOMPARE(r.value("x").toInt(), 8);
        QCOMPARE(r.value("y").toInt(), 0);
        QCOMPARE(r.value("w").toInt(), 8);
        QCOMPARE(r.value("h").toInt(), 4);
        QCOMPARE(f1.value("duration").toInt(), 200);
        const QJsonObject meta = root.value("meta").toObject();
        QCOMPARE(meta.value("app").toString(), QStringLiteral("ArtLab"));
        QCOMPARE(meta.value("image").toString(), QStringLiteral("heroi.png"));
        QCOMPARE(meta.value("size").toObject().value("w").toInt(), 24);
        QCOMPARE(meta.value("size").toObject().value("h").toInt(), 4);
        QCOMPARE(meta.value("scale").toInt(), 2);
    }

    void jsonFollowsRange()
    {
        QList<QRect> rects;
        const ExportOptions o = opts(1, true, 1, 2);
        const QImage img = buildSpritesheet(*s, o, sheet(SheetLayout::Row), &rects);
        QCOMPARE(img.size(), QSize(8, 2));
        QCOMPARE(img.pixel(0, 0), green);
        const QJsonArray frames =
            QJsonDocument::fromJson(spritesheetJson(*s, o, rects, QStringLiteral("x.png"), img.size()))
                .object().value("frames").toArray();
        QCOMPARE(frames.size(), 2);
        QCOMPARE(frames.at(0).toObject().value("filename").toString(), QStringLiteral("x_000"));
        QCOMPARE(frames.at(0).toObject().value("duration").toInt(), 200);
        QCOMPARE(frames.at(1).toObject().value("duration").toInt(), 300);
    }

    void exportSpritesheetWritesBoth()
    {
        const QString png = dir.filePath(QStringLiteral("heroi.png"));
        QString error;
        QVERIFY2(exportSpritesheet(*s, png, opts(), sheet(SheetLayout::Row), &error), qPrintable(error));
        const QImage back(png);
        QCOMPARE(back.size(), QSize(12, 2));
        QCOMPARE(back.pixel(4, 0), green);
        QFile json(dir.filePath(QStringLiteral("heroi.json")));
        QVERIFY(json.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(json.readAll()).object();
        QCOMPARE(root.value("frames").toArray().size(), 3);
        QCOMPARE(root.value("meta").toObject().value("image").toString(), QStringLiteral("heroi.png"));
    }

    void pngSequenceNames()
    {
        QCOMPARE(pngSequencePaths(QStringLiteral("d/x.png"), 3),
                 (QStringList{"d/x_000.png", "d/x_001.png", "d/x_002.png"}));
        QCOMPARE(pngSequencePaths(QStringLiteral("d/x.png"), 1200).first(), QStringLiteral("d/x_0000.png"));
        QCOMPARE(pngSequencePaths(QStringLiteral("d/x.png"), 1200).last(), QStringLiteral("d/x_1199.png"));
        QCOMPARE(pngSequencePaths(QStringLiteral("d/x"), 1), QStringList{"d/x_000.png"});
    }

    void exportPngSequenceWrites()
    {
        const QString base = dir.filePath(QStringLiteral("seq/x.png"));
        QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("seq")));
        QString error;
        QVERIFY2(exportPngSequence(*s, base, opts(1, true, 1, 2), &error), qPrintable(error));
        const QStringList files = QDir(dir.filePath(QStringLiteral("seq"))).entryList(QDir::Files, QDir::Name);
        QCOMPARE(files, (QStringList{"x_000.png", "x_001.png"}));
        QCOMPARE(QImage(dir.filePath(QStringLiteral("seq/x_000.png"))).pixel(0, 0), green);
        QCOMPARE(QImage(dir.filePath(QStringLiteral("seq/x_001.png"))).pixel(0, 0), blue);
    }

    void exportToMissingDirFails()
    {
        const QString png = dir.filePath(QStringLiteral("nao-existe/heroi.png"));
        QString error;
        QVERIFY(!exportSpritesheet(*s, png, opts(), sheet(SheetLayout::Row), &error));
        QVERIFY2(error.contains(QStringLiteral("heroi")), qPrintable(error));
        error.clear();
        QVERIFY(!exportPngSequence(*s, png, opts(), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("nao-existe"))));
    }
    void renderSheetGivesPngAndJson()
    {
        QString error;
        const QList<ExportFile> files = renderExportFiles(*s, ExportKind::Spritesheet, opts(2), sheet(SheetLayout::Row),
                                                          QStringLiteral("herói"), &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(files.size(), 2);
        QCOMPARE(files.at(0).name, QStringLiteral("herói.png"));
        QCOMPARE(files.at(1).name, QStringLiteral("herói.json"));
        QVERIFY(files.at(1).bytes.contains(QStringLiteral("\"herói.png\"").toUtf8()));
        const QImage image = QImage::fromData(files.at(0).bytes, "png");
        QCOMPARE(image.size(), exportResultSize(*s, ExportKind::Spritesheet, opts(2), sheet(SheetLayout::Row)));
    }

    void renderGifGivesOneFile()
    {
        QString error;
        const QList<ExportFile> files = renderExportFiles(*s, ExportKind::Gif, opts(), SheetOptions{},
                                                          QStringLiteral("anim"), &error);
        QCOMPARE(files.size(), 1);
        QCOMPARE(files.at(0).name, QStringLiteral("anim.gif"));
        QVERIFY(files.at(0).bytes.startsWith("GIF89a"));
    }

    void renderSequenceNames()
    {
        QString error;
        const QList<ExportFile> files = renderExportFiles(*s, ExportKind::PngSequence, opts(), SheetOptions{},
                                                          QStringLiteral("base"), &error);
        QCOMPARE(files.size(), 3);
        QCOMPARE(files.at(0).name, QStringLiteral("base_000.png"));
        QCOMPARE(files.at(1).name, QStringLiteral("base_001.png"));
        QCOMPARE(files.at(2).name, QStringLiteral("base_002.png"));
        QCOMPARE(QImage::fromData(files.at(2).bytes, "png").pixel(0, 0), blue);
    }

    void renderTooLargeFails()
    {
        auto big = Sprite::create(1024, 1024);
        QVERIFY(big);
        QString error;
        const QList<ExportFile> files = renderExportFiles(*big, ExportKind::Spritesheet, opts(10),
                                                          sheet(SheetLayout::Row), QStringLiteral("grande"), &error);
        QVERIFY(files.isEmpty());
        QVERIFY(error.contains(QStringLiteral("grande demais")));
    }

    void zipHoldsAllFiles()
    {
        const QList<ExportFile> files = {{QStringLiteral("herói.png"), QByteArray("png-bytes")},
                                         {QStringLiteral("herói.json"), QByteArray("{}")}};
        const QByteArray zipBytes = zipExportFiles(files);
        QVERIFY(!zipBytes.isEmpty());
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, zipBytes.constData(), size_t(zipBytes.size()), 0));
        QCOMPARE(int(mz_zip_reader_get_num_files(&zip)), 2);
        for (const ExportFile& file : files) {
            size_t size = 0;
            void* data = mz_zip_reader_extract_file_to_heap(&zip, file.name.toUtf8().constData(), &size, 0);
            QVERIFY2(data, qPrintable(file.name));
            QCOMPARE(QByteArray(static_cast<const char*>(data), qsizetype(size)), file.bytes);
            mz_free(data);
        }
        mz_zip_reader_end(&zip);
    }
};

QTEST_MAIN(TstExport)
#include "tst_export.moc"
