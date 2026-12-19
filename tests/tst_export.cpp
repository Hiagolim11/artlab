#include <QtTest>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "Export.h"
#include "PaletteVariants.h"
#include "Sprite.h"
#include "SpriteSlices.h"
#include "Tags.h"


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

    void jsonHasSlices()
    {
        SpriteSlice button;
        button.name = QStringLiteral("botao");
        button.color = qRgb(0x3A, 0x8F, 0xC0);
        button.bounds = QRect(1, 0, 2, 2);
        button.center = QRect(0, 0, 1, 1);
        button.pivot = QPoint(1, 2);
        SpriteSlice plain;
        plain.name = QStringLiteral("area");
        plain.bounds = QRect(0, 0, 4, 2);
        s->slices() = {button, plain};
        QList<QRect> rects;
        const ExportOptions o = opts(2);
        const QImage img = buildSpritesheet(*s, o, sheet(SheetLayout::Row), &rects);
        const QJsonArray slices =
            QJsonDocument::fromJson(spritesheetJson(*s, o, rects, QStringLiteral("x.png"), img.size()))
                .object().value("meta").toObject().value("slices").toArray();
        QCOMPARE(slices.size(), 2);
        const QJsonObject b = slices.at(0).toObject();
        QCOMPARE(b.value("name").toString(), QStringLiteral("botao"));
        QCOMPARE(b.value("color").toString(), QStringLiteral("#3a8fc0ff"));
        const QJsonArray keys = b.value("keys").toArray();
        QCOMPARE(keys.size(), 1);
        const QJsonObject k = keys.at(0).toObject();
        QCOMPARE(k.value("frame").toInt(-1), 0);
        const QJsonObject bounds = k.value("bounds").toObject();
        QCOMPARE(bounds.value("x").toInt(), 2);
        QCOMPARE(bounds.value("y").toInt(), 0);
        QCOMPARE(bounds.value("w").toInt(), 4);
        QCOMPARE(bounds.value("h").toInt(), 4);
        const QJsonObject center = k.value("center").toObject();
        QCOMPARE(center.value("x").toInt(-1), 0);
        QCOMPARE(center.value("y").toInt(-1), 0);
        QCOMPARE(center.value("w").toInt(), 2);
        QCOMPARE(center.value("h").toInt(), 2);
        const QJsonObject pivot = k.value("pivot").toObject();
        QCOMPARE(pivot.value("x").toInt(), 2);
        QCOMPARE(pivot.value("y").toInt(), 4);
        const QJsonObject k2 = slices.at(1).toObject().value("keys").toArray().at(0).toObject();
        QVERIFY(!k2.contains("center"));
        QVERIFY(!k2.contains("pivot"));
        QCOMPARE(k2.value("bounds").toObject().value("w").toInt(), 8);
    }

    void jsonSlicesEmptyArray()
    {
        QList<QRect> rects;
        const ExportOptions o = opts();
        const QImage img = buildSpritesheet(*s, o, sheet(SheetLayout::Row), &rects);
        const QJsonObject meta = QJsonDocument::fromJson(spritesheetJson(*s, o, rects, QStringLiteral("x.png"), img.size()))
                                     .object().value("meta").toObject();
        QVERIFY(meta.value("slices").isArray());
        QCOMPARE(meta.value("slices").toArray().size(), 0);
    }

    void jsonHasFrameTags()
    {
        s->addFrame(100);
        s->tags() = {FrameTag{QStringLiteral("walk"), 1, 3, qRgb(0x3A, 0x8F, 0xC0), TagDirection::Reverse}};
        QList<QRect> rects;
        const ExportOptions o = opts();
        const QImage img = buildSpritesheet(*s, o, sheet(SheetLayout::Row), &rects);
        const QJsonObject meta = QJsonDocument::fromJson(spritesheetJson(*s, o, rects, QStringLiteral("x.png"), img.size()))
                                     .object().value("meta").toObject();
        const QJsonArray tags = meta.value("frameTags").toArray();
        QCOMPARE(tags.size(), 1);
        const QJsonObject expected{{"name", "walk"}, {"from", 1}, {"to", 3}, {"direction", "reverse"}, {"color", "#3a8fc0ff"}};
        QCOMPARE(tags.at(0).toObject(), expected);

        s->tags().clear();
        const QJsonObject none = QJsonDocument::fromJson(spritesheetJson(*s, o, rects, QStringLiteral("x.png"), img.size()))
                                     .object().value("meta").toObject();
        QVERIFY(none.value("frameTags").isArray());
        QCOMPARE(none.value("frameTags").toArray().size(), 0);
    }

    void frameTagsFollowRange()
    {
        s->addFrame(100);
        s->tags() = {FrameTag{QStringLiteral("walk"), 1, 3, qRgb(0x3A, 0x8F, 0xC0), TagDirection::Forward}};
        auto tagsFor = [this](int first, int last) {
            QList<QRect> rects;
            const ExportOptions o = opts(1, true, first, last);
            const QImage img = buildSpritesheet(*s, o, sheet(SheetLayout::Row), &rects);
            return QJsonDocument::fromJson(spritesheetJson(*s, o, rects, QStringLiteral("x.png"), img.size()))
                .object().value("meta").toObject().value("frameTags").toArray();
        };
        const QJsonArray part = tagsFor(2, 3);
        QCOMPARE(part.size(), 1);
        QCOMPARE(part.at(0).toObject().value("from").toInt(), 0);
        QCOMPARE(part.at(0).toObject().value("to").toInt(), 1);
        QCOMPARE(tagsFor(0, 0).size(), 0);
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
    void tagFileNameKeepsLettersOnly()
    {
        QCOMPARE(tagFileName(QStringLiteral("Correr rápido!")), QStringLiteral("Correr_rápido"));
        QCOMPARE(tagFileName(QStringLiteral("a/b:c")), QStringLiteral("a_b_c"));
        QCOMPARE(tagFileName(QStringLiteral("../x")), QStringLiteral("x"));
        QCOMPARE(tagFileName(QStringLiteral("  ")), QStringLiteral("tag"));
    }

    void renderUsesVariant()
    {
        auto sp = Sprite::create(2, 2);
        sp->ensureCel(0, 0).setPixel(0, 0, red);
        sp->paletteVariants() = {PaletteVariant{QStringLiteral("verde"), {{red, green}}}};
        ExportOptions o = opts();
        QCOMPARE(renderExportFrame(*sp, 0, o).pixel(0, 0), red);
        o.paletteVariant = 0;
        QCOMPARE(renderExportFrame(*sp, 0, o).pixel(0, 0), green);
        QCOMPARE(renderExportFrame(*sp, 0, o).pixel(1, 1), qRgba(0, 0, 0, 0));
        QString error;
        const QString png = dir.filePath(QStringLiteral("variante.png"));
        QVERIFY2(exportSpritesheet(*sp, png, o, sheet(SheetLayout::Row), &error), qPrintable(error));
        QCOMPARE(QImage(png).pixel(0, 0), green);
        const QString gif = dir.filePath(QStringLiteral("variante.gif"));
        QVERIFY2(exportGif(*sp, gif, o, &error), qPrintable(error));
        QCOMPARE(QImage(gif).convertToFormat(QImage::Format_ARGB32).pixel(0, 0), green);
        o.paletteVariant = 5; // inválida: original
        QCOMPARE(renderExportFrame(*sp, 0, o).pixel(0, 0), red);
    }

    void variantPathsAreUnique()
    {
        auto sp = Sprite::create(4, 4);
        sp->paletteVariants() = {PaletteVariant{QStringLiteral("Vermelho"), {}},
                                 PaletteVariant{QStringLiteral("vermelho"), {}}, PaletteVariant{}};
        const QString base = dir.filePath(QStringLiteral("x.png"));
        QCOMPARE(variantExportPaths(*sp, base),
                 (QStringList{base, dir.filePath(QStringLiteral("x_Vermelho.png")),
                              dir.filePath(QStringLiteral("x_vermelho_2.png")),
                              dir.filePath(QStringLiteral("x_Variação_3.png"))}));
    }

    void tagExportPathsAreUnique()
    {
        auto sp = Sprite::create(4, 4);
        while (sp->frameCount() < 3)
            sp->addFrame();
        sp->tags() = {FrameTag{QStringLiteral("andar"), 0, 0}, FrameTag{QStringLiteral("andar"), 1, 1},
                      FrameTag{QStringLiteral("pular"), 2, 2}};
        const QString base = dir.filePath(QStringLiteral("heroi.gif"));
        QCOMPARE(tagExportPaths(*sp, base),
                 (QStringList{dir.filePath(QStringLiteral("heroi_andar.gif")),
                              dir.filePath(QStringLiteral("heroi_andar_2.gif")),
                              dir.filePath(QStringLiteral("heroi_pular.gif"))}));
    }

    void gifTagFollowsDirection()
    {
        auto sp = Sprite::create(4, 4);
        while (sp->frameCount() < 4)
            sp->addFrame();
        FrameTag ping{QStringLiteral("p"), 1, 3};
        ping.direction = TagDirection::PingPong;
        QCOMPARE(exportFrameList(*sp, tagExportOptions(opts(), ping, ExportKind::Gif)), (QList<int>{1, 2, 3, 2}));
        QCOMPARE(exportFrameList(*sp, tagExportOptions(opts(), ping, ExportKind::Spritesheet)), (QList<int>{1, 2, 3}));
        FrameTag back{QStringLiteral("r"), 0, 2};
        back.direction = TagDirection::Reverse;
        QCOMPARE(exportFrameList(*sp, tagExportOptions(opts(), back, ExportKind::Gif)), (QList<int>{2, 1, 0}));
        FrameTag one{QStringLiteral("u"), 1, 1};
        one.direction = TagDirection::PingPong;
        QCOMPARE(exportFrameList(*sp, tagExportOptions(opts(), one, ExportKind::Gif)), (QList<int>{1}));
    }

    void exportTagsWritesOneSheetPerTag()
    {
        auto sp = Sprite::create(4, 4);
        while (sp->frameCount() < 4)
            sp->addFrame();
        sp->tags() = {FrameTag{QStringLiteral("A"), 0, 1}, FrameTag{QStringLiteral("B"), 2, 3}};
        QStringList written;
        QString error;
        QVERIFY2(exportTags(*sp, ExportKind::Spritesheet, dir.filePath(QStringLiteral("heroi.png")), opts(),
                            sheet(SheetLayout::Row), &written, &error),
                 qPrintable(error));
        QCOMPARE(written, (QStringList{dir.filePath(QStringLiteral("heroi_A.png")),
                                       dir.filePath(QStringLiteral("heroi_B.png"))}));
        QCOMPARE(QImage(dir.filePath(QStringLiteral("heroi_A.png"))).size(), QSize(8, 4));
        QFile json(dir.filePath(QStringLiteral("heroi_A.json")));
        QVERIFY(json.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(json.readAll()).object();
        QCOMPARE(root.value(QStringLiteral("frames")).toArray().size(), 2);
        const QJsonArray tags = root.value(QStringLiteral("meta")).toObject().value(QStringLiteral("frameTags")).toArray();
        QCOMPARE(tags.size(), 1);
        QCOMPARE(tags.at(0).toObject().value(QStringLiteral("name")).toString(), QStringLiteral("A"));
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("heroi_B.json"))));
    }

    void exportTagsChecksAllBeforeWriting()
    {
        // 64×64 na escala 10 = células de 640×640; 200 numa linha passam do limite de memória.
        QTemporaryDir out;
        auto sp = Sprite::create(64, 64);
        while (sp->frameCount() < 201)
            sp->addFrame();
        sp->tags() = {FrameTag{QStringLiteral("ok"), 0, 0}, FrameTag{QStringLiteral("gigante"), 1, 200}};
        QStringList written;
        QString error;
        QVERIFY(!exportTags(*sp, ExportKind::Spritesheet, QDir(out.path()).filePath(QStringLiteral("x.png")), opts(10),
                            sheet(SheetLayout::Row), &written, &error));
        QVERIFY2(error.contains(QStringLiteral("gigante")), qPrintable(error));
        QVERIFY(written.isEmpty());
        QVERIFY(QDir(out.path()).entryList(QDir::Files).isEmpty());
    }

    void exportTagsNeedsTags()
    {
        auto sp = Sprite::create(4, 4);
        QStringList written;
        QString error;
        QVERIFY(!exportTags(*sp, ExportKind::Gif, dir.filePath(QStringLiteral("y.gif")), opts(), sheet(SheetLayout::Row),
                            &written, &error));
        QCOMPARE(error, QStringLiteral("O sprite não tem tags."));
    }
};

QTEST_MAIN(TstExport)
#include "tst_export.moc"
