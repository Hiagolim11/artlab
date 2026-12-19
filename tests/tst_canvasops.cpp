#include <QtTest>

#include "CanvasOps.h"
#include "Document.h"
#include "Sprite.h"
#include "SpriteSlices.h"

class TstCanvasOps : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb G = qRgba(0, 255, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);
    const QRgb Y = qRgba(255, 255, 0, 255);

    Sprite& s() { return doc->sprite(); }
    int steps() const { return doc->undoStack().count(); }

    void make(int w, int h) { doc = std::make_unique<Document>(Sprite::create(w, h)); }
    void dot(int x, int y, QRgb c, int frame = 0) { s().ensureCel(0, frame).setPixel(x, y, c); }
    QRgb px(int x, int y, int frame = 0) const { return doc->sprite().cel(0, frame).pixel(x, y); }
    int opaque(int frame = 0) const
    {
        const QImage& cel = doc->sprite().cel(0, frame);
        int n = 0;
        for (int y = 0; y < cel.height(); ++y)
            for (int x = 0; x < cel.width(); ++x)
                n += qAlpha(cel.pixel(x, y)) ? 1 : 0;
        return n;
    }

private slots:
    void resizeCanvasMovesSlices()
    {
        make(16, 16);
        SpriteSlice a;
        a.name = QStringLiteral("a");
        a.bounds = QRect(2, 2, 4, 4);
        SpriteSlice b;
        b.name = QStringLiteral("b");
        b.bounds = QRect(10, 10, 4, 4);
        s().slices() = {a, b};
        QVERIFY(resizeCanvas(*doc, {20, 20}, CanvasAnchor{1, 1}));
        QCOMPARE(s().slices().size(), size_t(2));
        QCOMPARE(s().slices()[0].bounds, QRect(4, 4, 4, 4));
        QVERIFY(resizeCanvas(*doc, {8, 8}, CanvasAnchor{0, 0}));
        QCOMPARE(s().slices().size(), size_t(1));
        QCOMPARE(s().slices()[0].name, QStringLiteral("a"));
        doc->undoStack().undo();
        doc->undoStack().undo();
        QCOMPARE(s().slices().size(), size_t(2));
        QCOMPARE(s().slices()[0], a);
        QCOMPARE(s().slices()[1], b);
    }

    void scaleSpriteScalesSlices()
    {
        make(16, 16);
        SpriteSlice a;
        a.name = QStringLiteral("a");
        a.bounds = QRect(2, 2, 4, 4);
        a.center = QRect(1, 1, 2, 2);
        a.pivot = QPoint(2, 4);
        s().slices() = {a};
        QVERIFY(scaleSprite(*doc, {32, 32}));
        QCOMPARE(s().slices()[0].bounds, QRect(4, 4, 8, 8));
        QCOMPARE(*s().slices()[0].center, QRect(2, 2, 4, 4));
        QCOMPARE(*s().slices()[0].pivot, QPoint(4, 8));
        doc->undoStack().undo();
        QCOMPARE(s().slices()[0], a);
    }

    void resizeKeepsLinks()
    {
        make(4, 4);
        Sprite& sp = doc->sprite();
        while (sp.frameCount() < 2)
            sp.addFrame();
        auto layers = sp.layersSnapshot();
        layers[0].links = {1, 1};
        sp.restoreLayers(layers);
        sp.ensureCel(0, 0).setPixel(0, 0, qRgba(255, 0, 0, 255));
        QVERIFY(scaleSprite(*doc, {sp.width() * 2, sp.height() * 2}));
        QVERIFY(sp.sameCel(0, 0, 1));
        QVERIFY(resizeCanvas(*doc, {sp.width() + 3, sp.height()}, CanvasAnchor{}));
        QVERIFY(sp.sameCel(0, 0, 1));
        doc->undoStack().undo();
        doc->undoStack().undo();
        QVERIFY(sp.sameCel(0, 0, 1));
    }

    void offsetTable()
    {
        QCOMPARE(canvasOffset({32, 32}, {48, 40}, {0, 0}), QPoint(0, 0));
        QCOMPARE(canvasOffset({32, 32}, {48, 40}, {1, 1}), QPoint(8, 4));
        QCOMPARE(canvasOffset({32, 32}, {48, 40}, {2, 2}), QPoint(16, 8));
        QCOMPARE(canvasOffset({32, 32}, {33, 33}, {1, 1}), QPoint(0, 0));
        QCOMPARE(canvasOffset({32, 32}, {29, 29}, {1, 1}), QPoint(-1, -1));
        QCOMPARE(canvasOffset({32, 32}, {29, 29}, {2, 2}), QPoint(-3, -3));
        QCOMPARE(canvasOffset({32, 32}, {48, 40}, {2, 0}), QPoint(16, 0));
    }

    void growKeepsArtAtAnchor()
    {
        make(4, 4);
        dot(0, 0, R);
        QString error;
        QVERIFY2(resizeCanvas(*doc, {8, 6}, {2, 2}, &error), qPrintable(error));
        QCOMPARE(s().size(), QSize(8, 6));
        QCOMPARE(s().cel(0, 0).size(), QSize(8, 6));
        QCOMPARE(px(4, 2), R);
        QCOMPARE(opaque(), 1);
        doc->undoStack().undo();
        QCOMPARE(s().size(), QSize(4, 4));
        QCOMPARE(px(0, 0), R);
        doc->undoStack().redo();
        QCOMPARE(s().size(), QSize(8, 6));
        QCOMPARE(px(4, 2), R);
    }

    void shrinkCrops()
    {
        make(4, 4);
        dot(3, 3, R);
        QVERIFY(resizeCanvas(*doc, {2, 2}, {0, 0}));
        QCOMPARE(s().cel(0, 0).size(), QSize(2, 2));
        QCOMPARE(opaque(), 0);
        doc->undoStack().undo();
        QVERIFY(resizeCanvas(*doc, {2, 2}, {2, 2}));
        QCOMPARE(px(1, 1), R);
        QCOMPARE(opaque(), 1);
    }

    void emptyCelStaysEmpty()
    {
        make(4, 4);
        s().addFrame();
        dot(1, 1, R, 0);
        QVERIFY(s().cel(0, 1).isNull());
        QVERIFY(resizeCanvas(*doc, {6, 6}, {1, 1}));
        QVERIFY(s().cel(0, 1).isNull());
        QVERIFY(scaleSprite(*doc, {12, 12}));
        QVERIFY(s().cel(0, 1).isNull());
        QCOMPARE(s().cel(0, 0).size(), QSize(12, 12));
    }

    void sameSizeIsNoOp()
    {
        make(4, 4);
        QVERIFY(!resizeCanvas(*doc, s().size(), {}));
        QVERIFY(!scaleSprite(*doc, s().size()));
        QCOMPARE(steps(), 0);
    }

    void invalidSizeFails()
    {
        make(4, 4);
        dot(0, 0, R);
        for (QSize bad : {QSize(0, 5), QSize(2049, 5), QSize(5, -1)}) {
            QString error;
            QVERIFY(!resizeCanvas(*doc, bad, {}, &error));
            QVERIFY(!error.isEmpty());
            error.clear();
            QVERIFY(!scaleSprite(*doc, bad, &error));
            QVERIFY(!error.isEmpty());
        }
        QCOMPARE(s().size(), QSize(4, 4));
        QCOMPARE(steps(), 0);
    }

    void tooManyPixelsFails()
    {
        make(1, 1);
        for (int f = 1; f < 65; ++f)
            s().addFrame();
        for (int f = 0; f < 65; ++f)
            dot(0, 0, R, f);
        QString error;
        QVERIFY(!resizeCanvas(*doc, {2048, 2048}, {}, &error));
        QVERIFY2(error.contains(QStringLiteral("grande demais")), qPrintable(error));
        error.clear();
        QVERIFY(!scaleSprite(*doc, {2048, 2048}, &error));
        QVERIFY2(error.contains(QStringLiteral("grande demais")), qPrintable(error));
        QCOMPARE(s().size(), QSize(1, 1));
        QCOMPARE(steps(), 0);
    }

    void scaleNearestNeighbour()
    {
        make(2, 2);
        dot(0, 0, R);
        dot(1, 0, G);
        dot(0, 1, B);
        dot(1, 1, Y);
        QVERIFY(scaleSprite(*doc, {4, 4}));
        QCOMPARE(s().size(), QSize(4, 4));
        QCOMPARE(px(1, 1), R);
        QCOMPARE(px(2, 0), G);
        QCOMPARE(px(0, 3), B);
        QCOMPARE(px(3, 3), Y);
        QCOMPARE(s().cel(0, 0).format(), QImage::Format_ARGB32);
        QVERIFY(scaleSprite(*doc, {2, 2}));
        QCOMPARE(px(0, 0), R);
        QCOMPARE(px(1, 0), G);
        QCOMPARE(px(0, 1), B);
        QCOMPARE(px(1, 1), Y);
    }

    void operationsClearSelectionAndSignal()
    {
        make(4, 4);
        doc->setSelection(QRect(0, 0, 2, 2));
        QSignalSpy spy(doc.get(), &Document::sizeChanged);
        QVERIFY(resizeCanvas(*doc, {3, 3}, {}));
        QCOMPARE(spy.count(), 1);
        QVERIFY(doc->selection().isEmpty());
        doc->setSelection(QRect(0, 0, 3, 3));
        doc->undoStack().undo();
        QCOMPARE(spy.count(), 2);
        QVERIFY(doc->selection().isEmpty());
    }

    void undoText()
    {
        make(4, 4);
        QVERIFY(resizeCanvas(*doc, {5, 5}, {}));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Tamanho da tela"));
        QVERIFY(scaleSprite(*doc, {10, 10}));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Redimensionar sprite"));
        QCOMPARE(steps(), 2);
    }
};

QTEST_MAIN(TstCanvasOps)
#include "tst_canvasops.moc"
