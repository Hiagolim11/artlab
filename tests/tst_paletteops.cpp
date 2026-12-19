#include <QtTest>

#include "Document.h"
#include "PaletteOps.h"
#include "LayerOps.h"
#include "FrameOps.h"
#include "Sprite.h"
#include "PaletteVariants.h"

class TstPaletteOps : public QObject
{
    Q_OBJECT
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);
    const QRgb G = qRgba(0, 255, 0, 255);

private slots:
    void editColorUnlinkedLeavesPixels()
    {
        Document doc(Sprite::create(4, 4));
        QVERIFY(setPaletteColors(doc, {R, B}, QStringLiteral("x")));
        doc.sprite().ensureCel(0, 0).setPixel(1, 1, R);
        QVERIFY(!editPaletteColor(doc, 0, R));
        QVERIFY(!editPaletteColor(doc, 5, B));
        QVERIFY(editPaletteColor(doc, 0, G));
        QCOMPARE(doc.undoStack().text(1), QStringLiteral("Editar cor"));
        QCOMPARE(doc.sprite().palette().colors(), (QList<QRgb>{G, B}));
        QCOMPARE(doc.sprite().cel(0, 0).pixel(1, 1), R);
    }

    void editTransparentColorLinkedLeavesPixels()
    {
        Document doc(Sprite::create(4, 4));
        const QRgb clear = qRgba(0, 0, 0, 0);
        QVERIFY(setPaletteColors(doc, {clear, R}, QStringLiteral("x")));
        doc.sprite().ensureCel(0, 0).setPixel(1, 1, R);
        QVERIFY(setPaletteLinked(doc, true));
        QVERIFY(editPaletteColor(doc, 0, G));
        QCOMPARE(doc.sprite().palette().colors(), (QList<QRgb>{G, R}));
        QCOMPARE(doc.sprite().cel(0, 0).pixel(0, 0), clear); // o vazio continua vazio
        QCOMPARE(doc.sprite().cel(0, 0).pixel(1, 1), R);
    }

    void editColorLinkedRecolors()
    {
        Document doc(Sprite::create(4, 4));
        Sprite& s = doc.sprite();
        QVERIFY(setPaletteColors(doc, {R, B}, QStringLiteral("x")));
        s.addFrame();
        s.addFrame();
        s.addLayer(QStringLiteral("Cima"));
        auto layers = s.layersSnapshot();
        layers[0].links = {0, 1, 1}; // quadros 1 e 2 ligados na camada 0
        s.restoreLayers(layers);
        s.ensureCel(0, 0).setPixel(0, 0, R);
        s.ensureCel(0, 1).setPixel(1, 0, R);
        s.ensureCel(1, 2).setPixel(2, 0, R);
        s.ensureCel(1, 2).setPixel(3, 0, B);
        s.layer(1).visible = false;
        s.layer(1).locked = true;
        QImage ref(4, 4, QImage::Format_ARGB32);
        ref.fill(R);
        const int refLayer = addReferenceLayer(doc, ref, QStringLiteral("ref"));
        QVERIFY(refLayer >= 0);
        QVERIFY(setPaletteVariants(doc, {PaletteVariant{QStringLiteral("v"), {ColorSwap{R, B}}}},
                                   QStringLiteral("Variações de paleta")));
        QVERIFY(setPaletteLinked(doc, true));
        const int before = doc.undoStack().count();

        QVERIFY(editPaletteColor(doc, 0, G));
        QCOMPARE(doc.undoStack().count(), before + 1);
        QCOMPARE(doc.undoStack().undoText(), QStringLiteral("Editar cor"));
        QCOMPARE(s.palette().colors(), (QList<QRgb>{G, B}));
        int drawing0 = -1;
        int drawing1 = -1;
        for (int l = 0; l < s.layerCount(); ++l) {
            if (s.layer(l).name == QStringLiteral("Cima"))
                drawing1 = l;
            else if (!s.layer(l).isReference())
                drawing0 = l;
        }
        QCOMPARE(s.cel(drawing0, 0).pixel(0, 0), G);
        QCOMPARE(s.cel(drawing0, 1).pixel(1, 0), G);
        QCOMPARE(s.cel(drawing0, 2).pixel(1, 0), G); // ligado ao quadro 1
        QCOMPARE(s.cel(drawing1, 2).pixel(2, 0), G); // oculta e travada também
        QCOMPARE(s.cel(drawing1, 2).pixel(3, 0), B);
        QCOMPARE(s.layer(refLayer).referenceImage.pixel(0, 0), R);
        QCOMPARE(s.paletteVariants()[0].swaps[0], (ColorSwap{G, B}));

        doc.undoStack().undo();
        QCOMPARE(s.palette().colors(), (QList<QRgb>{R, B}));
        QCOMPARE(s.cel(drawing0, 0).pixel(0, 0), R);
        QCOMPARE(s.cel(drawing0, 2).pixel(1, 0), R);
        QCOMPARE(s.cel(drawing1, 2).pixel(2, 0), R);
        QCOMPARE(s.paletteVariants()[0].swaps[0], (ColorSwap{R, B}));
    }

    void setColorsIsOneStep()
    {
        Document doc(Sprite::create(4, 4));
        QSignalSpy spy(&doc, &Document::paletteChanged);
        QVERIFY(setPaletteColors(doc, {R, B}, QStringLiteral("Editar cor")));
        QCOMPARE(doc.sprite().palette().colors(), (QList<QRgb>{R, B}));
        QCOMPARE(doc.undoStack().count(), 1);
        QCOMPARE(doc.undoStack().text(0), QStringLiteral("Editar cor"));
        QCOMPARE(spy.count(), 1);
        doc.undoStack().undo();
        QCOMPARE(doc.sprite().palette().colors().size(), 32);
        QCOMPARE(spy.count(), 2);
    }

    void sameColorsPushesNothing()
    {
        Document doc(Sprite::create(4, 4));
        QVERIFY(!setPaletteColors(doc, doc.sprite().palette().colors(), QStringLiteral("x")));
        QCOMPARE(doc.undoStack().count(), 0);
    }

    void moreThan256IsRefused()
    {
        Document doc(Sprite::create(4, 4));
        QVERIFY(!setPaletteColors(doc, QList<QRgb>(257, R), QStringLiteral("x")));
        QVERIFY(setPaletteColors(doc, QList<QRgb>(256, R), QStringLiteral("x")));
    }
    void addPaletteColorsSkipsExisting()
    {
        Document doc(Sprite::create(4, 4));
        const QRgb A = qRgba(10, 20, 30, 255);
        const QRgb C = qRgba(90, 80, 70, 255);
        QVERIFY(setPaletteColors(doc, {A}, QStringLiteral("x")));
        QCOMPARE(addPaletteColors(doc, {A, B, B, C}, QStringLiteral("Adicionar rampa")), 2);
        QCOMPARE(doc.sprite().palette().colors(), (QList<QRgb>{A, B, C}));
        QCOMPARE(doc.undoStack().count(), 2);
        QCOMPARE(doc.undoStack().text(1), QStringLiteral("Adicionar rampa"));
        QCOMPARE(addPaletteColors(doc, {A}, QStringLiteral("Adicionar rampa")), 0);
        QCOMPARE(doc.undoStack().count(), 2);

        QList<QRgb> full;
        for (int i = 0; i < 255; ++i)
            full << qRgba(i, 0, 1, 255);
        QVERIFY(setPaletteColors(doc, full, QStringLiteral("x")));
        QCOMPARE(addPaletteColors(doc, {qRgba(1, 2, 3, 255), qRgba(4, 5, 6, 255)}, QStringLiteral("Adicionar rampa")), 1);
        QCOMPARE(doc.sprite().palette().colors().size(), 256);
    }
};

QTEST_MAIN(TstPaletteOps)
#include "tst_paletteops.moc"
