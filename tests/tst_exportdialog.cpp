#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardItemModel>

#include "ExportDialog.h"
#include "PaletteVariants.h"
#include "SliceDialog.h"
#include "Sprite.h"
#include "Document.h"
#include "TilemapOps.h"

namespace {

// Sprite 8×8 com 5 quadros.
std::unique_ptr<Sprite> makeSprite()
{
    auto sprite = Sprite::create(8, 8);
    while (sprite->frameCount() < 5)
        sprite->addFrame();
    return sprite;
}

template <class T>
T* child(QObject* parent, const char* name)
{
    T* w = parent->findChild<T*>(QLatin1String(name));
    if (!w)
        qWarning("filho não encontrado: %s", name);
    return w;
}

QPushButton* okButton(QDialog* d)
{
    return child<QDialogButtonBox>(d, "buttons")->button(QDialogButtonBox::Ok);
}

} // namespace

class TstExportDialog : public QObject
{
    Q_OBJECT

private slots:
    void godotKindNeedsTilemap()
    {
        auto sprite = makeSprite();
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        {
            ExportDialog d(*sprite, initial);
            auto* kind = child<QComboBox>(&d, "kindCombo");
            QCOMPARE(kind->count(), 4);
            QCOMPARE(kind->itemText(3), QStringLiteral("Godot 4 (tilemap)"));
            auto* model = qobject_cast<QStandardItemModel*>(kind->model());
            QVERIFY(model);
            QVERIFY(!model->item(3)->isEnabled());
            QCOMPARE(model->item(3)->toolTip(), QStringLiteral("Precisa de uma camada de tilemap com peças"));
        }
        initial.kind = ExportKind::GodotTilemap; // pedido antigo, mas este sprite não tem tilemap
        {
            ExportDialog d(*sprite, initial);
            QCOMPARE(d.request().kind, ExportKind::Spritesheet);
        }

        Document doc(makeSprite());
        doc.sprite().tags() = {FrameTag{QStringLiteral("andar"), 0, 1}};
        QCOMPARE(addTilemapLayer(doc, 0, QSize(8, 8)), 1);
        QImage tile(8, 8, QImage::Format_ARGB32);
        tile.fill(Qt::red);
        QCOMPARE(addTile(doc, tile), 0);
        initial.path = QStringLiteral("a/x.tscn");
        initial.tag = kExportEachTag;
        ExportDialog d(doc.sprite(), initial);
        auto* kind = child<QComboBox>(&d, "kindCombo");
        QVERIFY(qobject_cast<QStandardItemModel*>(kind->model())->item(3)->isEnabled());
        QCOMPARE(d.request().kind, ExportKind::GodotTilemap);
        QCOMPARE(child<QLineEdit>(&d, "pathEdit")->text(), QStringLiteral("a/x.tscn"));
        for (const char* name : {"scaleSpin", "fromSpin", "toSpin"})
            QVERIFY2(!child<QSpinBox>(&d, name)->isEnabled(), name);
        for (const char* name : {"framesCombo", "paletteCombo"})
            QVERIFY2(!child<QComboBox>(&d, name)->isEnabled(), name);
        QVERIFY(!child<QCheckBox>(&d, "visibleOnlyCheck")->isEnabled());
        QVERIFY(!child<QGroupBox>(&d, "sheetGroup")->isEnabled());
        QCOMPARE(child<QLabel>(&d, "sizeLabel")->text(),
                 QStringLiteral("3 arquivos: x.tscn, x_tileset.tres e x_tileset.png"));
        QVERIFY(okButton(&d)->isEnabled());
        QCOMPARE(d.request().kind, ExportKind::GodotTilemap);
        QCOMPARE(d.request().tag, -1); // o Godot exporta o mapa, não quadros
        QCOMPARE(d.request().variant, -1);

        kind->setCurrentIndex(0);
        QCOMPARE(child<QLineEdit>(&d, "pathEdit")->text(), QStringLiteral("a/x.png"));
        QVERIFY(child<QSpinBox>(&d, "scaleSpin")->isEnabled());
        QVERIFY(child<QComboBox>(&d, "framesCombo")->isEnabled());
        kind->setCurrentIndex(3);
        QCOMPARE(child<QLineEdit>(&d, "pathEdit")->text(), QStringLiteral("a/x.tscn"));
    }

    void exportDefaults()
    {
        auto sprite = makeSprite();
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        ExportDialog d(*sprite, initial);
        QCOMPARE(d.windowTitle(), QStringLiteral("Exportar"));
        QCOMPARE(child<QComboBox>(&d, "kindCombo")->currentText(), QStringLiteral("Spritesheet PNG"));
        QCOMPARE(child<QSpinBox>(&d, "scaleSpin")->value(), 1);
        QCOMPARE(child<QSpinBox>(&d, "scaleSpin")->minimum(), 1);
        QCOMPARE(child<QSpinBox>(&d, "scaleSpin")->maximum(), 10);
        QCOMPARE(child<QSpinBox>(&d, "scaleSpin")->suffix(), QStringLiteral("×"));
        QVERIFY(child<QCheckBox>(&d, "visibleOnlyCheck")->isChecked());
        QCOMPARE(child<QSpinBox>(&d, "fromSpin")->value(), 1);
        QCOMPARE(child<QSpinBox>(&d, "toSpin")->value(), 5);
        QCOMPARE(child<QSpinBox>(&d, "toSpin")->maximum(), 5);
        QCOMPARE(child<QComboBox>(&d, "layoutCombo")->currentText(), QStringLiteral("Em linha"));
        QCOMPARE(child<QSpinBox>(&d, "spacingSpin")->value(), 0);
        QCOMPARE(okButton(&d)->text(), QStringLiteral("Exportar"));
        QVERIFY(okButton(&d)->isEnabled());

        ExportRequest expected = initial;
        expected.options.lastFrame = 4;
        QCOMPARE(d.request(), expected);
    }

    void initialRequestIsShown()
    {
        auto sprite = makeSprite();
        ExportRequest initial;
        initial.kind = ExportKind::PngSequence;
        initial.path = QStringLiteral("c/z.png");
        initial.options = {4, false, 1, 2, {}};
        initial.sheet = {SheetLayout::Grid, 3, 2};
        ExportDialog d(*sprite, initial);
        QCOMPARE(d.request(), initial);
    }

    void exportFieldsMapToRequest()
    {
        auto sprite = makeSprite();
        ExportDialog d(*sprite, ExportRequest{});
        child<QComboBox>(&d, "kindCombo")->setCurrentIndex(1);
        child<QSpinBox>(&d, "scaleSpin")->setValue(3);
        child<QCheckBox>(&d, "visibleOnlyCheck")->setChecked(false);
        child<QSpinBox>(&d, "fromSpin")->setValue(2);
        child<QSpinBox>(&d, "toSpin")->setValue(4);
        const ExportRequest r = d.request();
        QCOMPARE(r.kind, ExportKind::Gif);
        QCOMPARE(r.options, (ExportOptions{3, false, 1, 3, {}}));
    }

    void kindChangesExtension()
    {
        auto sprite = makeSprite();
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        ExportDialog d(*sprite, initial);
        auto* kind = child<QComboBox>(&d, "kindCombo");
        auto* path = child<QLineEdit>(&d, "pathEdit");
        kind->setCurrentIndex(1);
        QCOMPARE(path->text(), QStringLiteral("a/x.gif"));
        kind->setCurrentIndex(2);
        QCOMPARE(path->text(), QStringLiteral("a/x.png"));
        QCOMPARE(kind->currentText(), QStringLiteral("PNGs soltos"));
        path->setText(QStringLiteral("a.b/semext"));
        kind->setCurrentIndex(1);
        QCOMPARE(path->text(), QStringLiteral("a.b/semext.gif"));
    }

    void sheetControlsFollowKind()
    {
        auto sprite = makeSprite();
        ExportDialog d(*sprite, ExportRequest{});
        auto* group = child<QGroupBox>(&d, "sheetGroup");
        auto* columns = child<QSpinBox>(&d, "columnsSpin");
        QVERIFY(group->isEnabled());
        QVERIFY(!columns->isEnabled());
        child<QComboBox>(&d, "kindCombo")->setCurrentIndex(1);
        QVERIFY(!group->isEnabled());
        child<QComboBox>(&d, "kindCombo")->setCurrentIndex(0);
        QVERIFY(group->isEnabled());
        child<QComboBox>(&d, "layoutCombo")->setCurrentIndex(2);
        QCOMPARE(child<QComboBox>(&d, "layoutCombo")->currentText(), QStringLiteral("Em grade"));
        QVERIFY(columns->isEnabled());
        QCOMPARE(columns->minimum(), 1);
        QCOMPARE(columns->maximum(), 999);
        columns->setValue(2);
        child<QSpinBox>(&d, "spacingSpin")->setValue(3);
        QCOMPARE(d.request().sheet, (SheetOptions{SheetLayout::Grid, 2, 3}));
        QCOMPARE(child<QSpinBox>(&d, "spacingSpin")->maximum(), 64);
    }

    void sizeLabelShowsResult()
    {
        auto sprite = makeSprite();
        ExportDialog d(*sprite, ExportRequest{});
        auto* label = child<QLabel>(&d, "sizeLabel");
        child<QSpinBox>(&d, "scaleSpin")->setValue(2);
        QCOMPARE(label->text(), QStringLiteral("Resultado: 80×16 px"));
        child<QComboBox>(&d, "layoutCombo")->setCurrentIndex(2);
        child<QSpinBox>(&d, "columnsSpin")->setValue(2);
        child<QSpinBox>(&d, "spacingSpin")->setValue(1);
        QCOMPARE(label->text(), QStringLiteral("Resultado: 33×50 px"));
        child<QSpinBox>(&d, "toSpin")->setValue(1);
        QCOMPARE(label->text(), QStringLiteral("Resultado: 16×16 px"));
        child<QComboBox>(&d, "kindCombo")->setCurrentIndex(1);
        child<QSpinBox>(&d, "toSpin")->setValue(5);
        QCOMPARE(label->text(), QStringLiteral("Resultado: 16×16 px"));
    }

    void tooLargeDisablesExport()
    {
        auto big = Sprite::create(1024, 1024);
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        initial.kind = ExportKind::PngSequence;
        ExportDialog d(*big, initial);
        auto* scale = child<QSpinBox>(&d, "scaleSpin");
        auto* label = child<QLabel>(&d, "sizeLabel");
        scale->setValue(9);
        QVERIFY(!okButton(&d)->isEnabled());
        QCOMPARE(label->text(), QStringLiteral("Resultado: 9216×9216 px — grande demais para exportar"));
        scale->setValue(8);
        QVERIFY(okButton(&d)->isEnabled());
        QCOMPARE(label->text(), QStringLiteral("Resultado: 8192×8192 px"));
    }

    void rangeStaysOrdered()
    {
        auto sprite = makeSprite();
        ExportDialog d(*sprite, ExportRequest{});
        auto* from = child<QSpinBox>(&d, "fromSpin");
        auto* to = child<QSpinBox>(&d, "toSpin");
        to->setValue(2);
        from->setValue(4);
        QCOMPARE(to->value(), 4);
        to->setValue(3);
        QCOMPARE(from->value(), 3);
    }

    void okNeedsPath()
    {
        auto sprite = makeSprite();
        ExportDialog d(*sprite, ExportRequest{});
        QVERIFY(!okButton(&d)->isEnabled());
        child<QLineEdit>(&d, "pathEdit")->setText(QStringLiteral("x.png"));
        QVERIFY(okButton(&d)->isEnabled());
        child<QLineEdit>(&d, "pathEdit")->setText(QStringLiteral("   "));
        QVERIFY(!okButton(&d)->isEnabled());
    }

    void browseUsesHook()
    {
        auto sprite = makeSprite();
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        ExportDialog d(*sprite, initial);
        QString answer = QStringLiteral("b/y.gif");
        QString suggested;
        ExportKind askedKind = ExportKind::Spritesheet;
        d.askPath = [&](const QString& s, ExportKind k) {
            suggested = s;
            askedKind = k;
            return answer;
        };
        child<QComboBox>(&d, "kindCombo")->setCurrentIndex(1);
        auto* browse = child<QPushButton>(&d, "browseButton");
        QCOMPARE(browse->text(), QStringLiteral("Escolher…"));
        browse->click();
        QCOMPARE(suggested, QStringLiteral("a/x.gif"));
        QCOMPARE(askedKind, ExportKind::Gif);
        QCOMPARE(child<QLineEdit>(&d, "pathEdit")->text(), QStringLiteral("b/y.gif"));
        answer.clear();
        browse->click();
        QCOMPARE(child<QLineEdit>(&d, "pathEdit")->text(), QStringLiteral("b/y.gif"));
    }

    void sliceCountsCells()
    {
        QImage image(64, 32, QImage::Format_ARGB32);
        image.fill(Qt::red);
        SliceDialog d(image);
        QCOMPARE(d.windowTitle(), QStringLiteral("Importar spritesheet"));
        QCOMPARE(child<QSpinBox>(&d, "cellWidthSpin")->value(), 16);
        QCOMPARE(child<QSpinBox>(&d, "cellHeightSpin")->maximum(), 2048);
        QCOMPARE(child<QSpinBox>(&d, "marginSpin")->maximum(), 512);
        QVERIFY(child<QCheckBox>(&d, "dropEmptyCheck")->isChecked());
        QCOMPARE(child<QLabel>(&d, "countLabel")->text(), QStringLiteral("8 quadros"));
        QVERIFY(okButton(&d)->isEnabled());
        QVERIFY(!child<QLabel>(&d, "slicePreview")->pixmap().isNull());
        child<QSpinBox>(&d, "cellWidthSpin")->setValue(100);
        QCOMPARE(child<QLabel>(&d, "countLabel")->text(), QStringLiteral("0 quadros"));
        QVERIFY(!okButton(&d)->isEnabled());
    }

    void sliceCountSkipsEmptyAtEnd()
    {
        QImage image(64, 16, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        image.setPixel(20, 5, qRgb(255, 0, 0));
        SliceDialog d(image);
        QCOMPARE(child<QLabel>(&d, "countLabel")->text(), QStringLiteral("2 quadros"));
        child<QCheckBox>(&d, "dropEmptyCheck")->setChecked(false);
        QCOMPARE(child<QLabel>(&d, "countLabel")->text(), QStringLiteral("4 quadros"));
    }

    void sliceDefaultFitsSmallImage()
    {
        QImage image(10, 40, QImage::Format_ARGB32);
        image.fill(Qt::red);
        SliceDialog d(image);
        QCOMPARE(d.options().cellWidth, 10);
        QCOMPARE(d.options().cellHeight, 16);
    }

    void sliceOptionsMapped()
    {
        QImage image(64, 32, QImage::Format_ARGB32);
        image.fill(Qt::red);
        SliceDialog d(image);
        child<QSpinBox>(&d, "cellWidthSpin")->setValue(8);
        child<QSpinBox>(&d, "cellHeightSpin")->setValue(8);
        child<QSpinBox>(&d, "marginSpin")->setValue(1);
        child<QSpinBox>(&d, "spacingSpin")->setValue(2);
        child<QCheckBox>(&d, "dropEmptyCheck")->setChecked(false);
        QCOMPARE(d.options(), (SliceOptions{8, 8, 1, 2, false}));
    }

    void framesComboListsTags()
    {
        auto sprite = makeSprite();
        sprite->tags() = {FrameTag{QStringLiteral("andar"), 0, 1}, FrameTag{QStringLiteral("pular"), 2, 4}};
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        ExportDialog d(*sprite, initial);
        auto* frames = child<QComboBox>(&d, "framesCombo");
        QVERIFY(frames->isEnabled());
        QStringList items;
        for (int i = 0; i < frames->count(); ++i)
            items.append(frames->itemText(i));
        QCOMPARE(items, (QStringList{QStringLiteral("Intervalo"), QStringLiteral("Tag: andar (1–2)"),
                                     QStringLiteral("Tag: pular (3–5)"), QStringLiteral("Cada tag num arquivo")}));
        QCOMPARE(d.request().tag, -1);

        frames->setCurrentIndex(2);
        QCOMPARE(child<QSpinBox>(&d, "fromSpin")->value(), 3);
        QCOMPARE(child<QSpinBox>(&d, "toSpin")->value(), 5);
        QVERIFY(!child<QSpinBox>(&d, "fromSpin")->isEnabled());
        QVERIFY(!child<QSpinBox>(&d, "toSpin")->isEnabled());
        QCOMPARE(d.request().tag, 1);
        QCOMPARE(d.request().options.firstFrame, 2);
        QCOMPARE(d.request().options.lastFrame, 4);

        frames->setCurrentIndex(3);
        QCOMPARE(d.request().tag, kExportEachTag);
        QVERIFY(!child<QSpinBox>(&d, "fromSpin")->isEnabled());
        QVERIFY2(child<QLabel>(&d, "sizeLabel")->text().startsWith(QStringLiteral("2 arquivos")),
                 qPrintable(child<QLabel>(&d, "sizeLabel")->text()));

        frames->setCurrentIndex(0);
        QCOMPARE(d.request().tag, -1);
        QVERIFY(child<QSpinBox>(&d, "fromSpin")->isEnabled());
        QVERIFY(child<QSpinBox>(&d, "toSpin")->isEnabled());
    }

    void framesComboWithoutTags()
    {
        auto sprite = makeSprite();
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        initial.tag = 3;
        ExportDialog d(*sprite, initial);
        auto* frames = child<QComboBox>(&d, "framesCombo");
        QCOMPARE(frames->count(), 1);
        QCOMPARE(frames->itemText(0), QStringLiteral("Intervalo"));
        QVERIFY(!frames->isEnabled());
        QCOMPARE(d.request().tag, -1);
    }

    void paletteComboChoosesVariant()
    {
        auto sprite = makeSprite();
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        initial.variant = 4;
        {
            ExportDialog d(*sprite, initial);
            auto* palette = child<QComboBox>(&d, "paletteCombo");
            QCOMPARE(palette->count(), 1);
            QCOMPARE(palette->itemText(0), QStringLiteral("Original"));
            QVERIFY(!palette->isEnabled());
            QCOMPARE(d.request().variant, -1);
            QCOMPARE(d.request().options.paletteVariant, -1);
        }
        sprite->paletteVariants() = {PaletteVariant{QStringLiteral("A"), {}}, PaletteVariant{QStringLiteral("B"), {}}};
        ExportDialog d(*sprite, initial);
        auto* palette = child<QComboBox>(&d, "paletteCombo");
        QVERIFY(palette->isEnabled());
        QStringList items;
        for (int i = 0; i < palette->count(); ++i)
            items.append(palette->itemText(i));
        QCOMPARE(items, (QStringList{QStringLiteral("Original"), QStringLiteral("Variação: A"),
                                     QStringLiteral("Variação: B"), QStringLiteral("Cada variação num arquivo")}));
        QCOMPARE(d.request().variant, -1);
        palette->setCurrentIndex(2);
        QCOMPARE(d.request().variant, 1);
        QCOMPARE(d.request().options.paletteVariant, 1);
        palette->setCurrentIndex(3);
        QCOMPARE(d.request().variant, kExportEachVariant);
        QCOMPARE(d.request().options.paletteVariant, -1);
        initial.variant = kExportEachVariant;
        ExportDialog again(*sprite, initial);
        QCOMPARE(again.request().variant, kExportEachVariant);
        initial.variant = 0;
        ExportDialog first(*sprite, initial);
        QCOMPARE(first.request().variant, 0);
    }

    void initialTagIsSelected()
    {
        auto sprite = makeSprite();
        sprite->tags() = {FrameTag{QStringLiteral("andar"), 0, 1}, FrameTag{QStringLiteral("pular"), 2, 4}};
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        initial.tag = 1;
        ExportDialog d(*sprite, initial);
        QCOMPARE(child<QComboBox>(&d, "framesCombo")->currentIndex(), 2);
        QCOMPARE(child<QSpinBox>(&d, "fromSpin")->value(), 3);
        QCOMPARE(d.request().tag, 1);
        initial.tag = kExportEachTag;
        ExportDialog e(*sprite, initial);
        QCOMPARE(child<QComboBox>(&e, "framesCombo")->currentIndex(), 3);
    }

    void eachTagSizeOnTinySprite()
    {
        auto sprite = Sprite::create(1, 1);
        sprite->tags() = {FrameTag{QStringLiteral("a"), 0, 0}};
        ExportRequest initial;
        initial.path = QStringLiteral("a/x.png");
        initial.tag = kExportEachTag;
        ExportDialog d(*sprite, initial);
        QCOMPARE(child<QLabel>(&d, "sizeLabel")->text(), QStringLiteral("1 arquivo — o maior: 1×1 px"));
    }

    void gifTagSizeCountsPingPong()
    {
        // 640×640 por quadro: 400 quadros cabem no limite do GIF, os 798 do vai e volta não.
        auto sprite = Sprite::create(64, 64);
        while (sprite->frameCount() < 400)
            sprite->addFrame();
        FrameTag tag{QStringLiteral("vai"), 0, 399};
        tag.direction = TagDirection::PingPong;
        sprite->tags() = {tag};
        ExportRequest initial;
        initial.kind = ExportKind::Gif;
        initial.path = QStringLiteral("a/x.gif");
        initial.options.scale = 10;
        ExportDialog d(*sprite, initial);
        QVERIFY(okButton(&d)->isEnabled());
        child<QComboBox>(&d, "framesCombo")->setCurrentIndex(1);
        QVERIFY2(child<QLabel>(&d, "sizeLabel")->text().contains(QStringLiteral("grande demais")),
                 qPrintable(child<QLabel>(&d, "sizeLabel")->text()));
        QVERIFY(!okButton(&d)->isEnabled());
    }

    // Capturas dos dois diálogos (para conferir o visual): ARTLAB_SCREENSHOT_DIR=<pasta>.
    void screenshot()
    {
        const QString dir = qEnvironmentVariable("ARTLAB_SCREENSHOT_DIR");
        if (dir.isEmpty())
            QSKIP("defina ARTLAB_SCREENSHOT_DIR=<pasta> para gerar as capturas");
        auto sprite = makeSprite();
        sprite->tags() = {FrameTag{QStringLiteral("andar"), 0, 1}, FrameTag{QStringLiteral("pular"), 2, 4}};
        ExportRequest initial;
        initial.path = QStringLiteral("/home/eu/sprites/heroi.png");
        initial.tag = kExportEachTag;
        initial.options.scale = 4;
        initial.sheet.layout = SheetLayout::Grid;
        initial.sheet.columns = 3;
        ExportDialog e(*sprite, initial);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        QVERIFY(e.grab().save(dir + QStringLiteral("/exportar.png")));

        QImage sheet(96, 40, QImage::Format_ARGB32);
        sheet.fill(Qt::transparent);
        for (int i = 0; i < 5; ++i)
            for (int y = 4; y < 14; ++y)
                for (int x = 3 + i * 16; x < 13 + i * 16; ++x)
                    sheet.setPixel(x, y + (i % 2) * 16, qRgb(0xf2, 0xa4 - i * 20, 0x3c));
        SliceDialog s(sheet);
        s.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s));
        QVERIFY(s.grab().save(dir + QStringLiteral("/fatiar.png")));
    }
};

QTEST_MAIN(TstExportDialog)
#include "tst_exportdialog.moc"
