#include <QtTest>

#include "Document.h"
#include "FloatingSelection.h"
#include "RegionOps.h"
#include "Rotate.h"
#include "Sprite.h"

class TstSelection : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

    QRgb px(int x, int y) const
    {
        const QImage& c = doc->sprite().cel(0, 0);
        return c.isNull() ? 0u : c.pixel(x, y);
    }
    void put(int x, int y, QRgb c) { doc->sprite().ensureCel(0, 0).setPixel(x, y, c); }
    int steps() const { return doc->undoStack().count(); }

    // L: (0,0) (0,1) (0,2) (1,2) (2,2), dentro do retângulo (0,0,3,3).
    static QRegion ell() { return QRegion(0, 0, 1, 3) + QRegion(1, 2, 2, 1); }

private slots:
    void init() { doc = std::make_unique<Document>(Sprite::create(16, 16)); }

    void setSelectionClipsAndSignals()
    {
        QSignalSpy spy(doc.get(), &Document::selectionChanged);
        doc->setSelection(QRect(-2, -2, 6, 6));
        QCOMPARE(doc->selection(), QRegion(0, 0, 4, 4));
        QCOMPARE(spy.count(), 1);
        doc->setSelection(QRect(0, 0, 4, 4));
        QCOMPARE(spy.count(), 1);
        doc->setSelection(QRect(40, 40, 3, 3));
        QVERIFY(doc->selection().isEmpty());
        QCOMPARE(steps(), 0);
    }

    void copyReturnsRegion()
    {
        put(2, 2, R);
        doc->setSelection(QRect(2, 2, 2, 2));
        const QImage img = copySelection(*doc, 0, 0);
        QCOMPARE(img.size(), QSize(2, 2));
        QCOMPARE(img.pixel(0, 0), R);
        QCOMPARE(img.pixel(1, 1), 0u);
    }

    void copyOfEmptyCelIsTransparent()
    {
        const QImage img = copySelection(*doc, 0, 0);
        QCOMPARE(img.size(), QSize(16, 16));
        QCOMPARE(img.pixel(3, 3), 0u);
    }

    void deleteClearsSelectionOneStep()
    {
        put(2, 2, R);
        put(9, 9, R);
        doc->setSelection(QRect(0, 0, 4, 4));
        QVERIFY(deleteSelection(*doc, 0, 0));
        QCOMPARE(px(2, 2), 0u);
        QCOMPARE(px(9, 9), R);
        QCOMPARE(steps(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Apagar"));
        doc->undoStack().undo();
        QCOMPARE(px(2, 2), R);
    }

    void deleteWithoutSelectionClearsLayer()
    {
        put(2, 2, R);
        put(15, 15, R);
        QVERIFY(deleteSelection(*doc, 0, 0));
        QCOMPARE(px(15, 15), 0u);
        QVERIFY(!deleteSelection(*doc, 0, 0)); // já vazia
        QCOMPARE(steps(), 1);
    }

    void cutCopiesAndClears()
    {
        put(3, 3, R);
        doc->setSelection(QRect(3, 3, 1, 1));
        QImage copied;
        QVERIFY(cutSelection(*doc, 0, 0, &copied));
        QCOMPARE(copied.pixel(0, 0), R);
        QCOMPARE(px(3, 3), 0u);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Recortar"));
    }

    void flipHorizontalInsideSelection()
    {
        put(0, 0, R);
        doc->setSelection(QRect(0, 0, 4, 1));
        QVERIFY(flipSelection(*doc, 0, 0, Qt::Horizontal));
        QCOMPARE(px(3, 0), R);
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Espelhar horizontal"));
        QVERIFY(!flipSelection(*doc, 0, 0, Qt::Vertical)); // 1 linha: nada muda
        QCOMPARE(steps(), 1);
    }

    void flipVerticalWholeLayer()
    {
        put(2, 0, R);
        QVERIFY(flipSelection(*doc, 0, 0, Qt::Vertical));
        QCOMPARE(px(2, 15), R);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Espelhar vertical"));
    }

    void rotateNonSquareSelection()
    {
        put(2, 2, R);
        doc->setSelection(QRect(2, 2, 4, 2));
        QVERIFY(rotateSelection(*doc, 0, 0, true));
        QCOMPARE(doc->selection(), QRegion(3, 1, 2, 4));
        QCOMPARE(px(4, 1), R);
        QCOMPARE(px(2, 2), 0u);
        QCOMPARE(steps(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Girar 90° horário"));
        doc->undoStack().undo();
        QCOMPARE(doc->selection(), QRegion(2, 2, 4, 2));
        QCOMPARE(px(2, 2), R);
        QCOMPARE(px(4, 1), 0u);
    }

    void rotateCounterClockwise()
    {
        put(2, 2, R);
        doc->setSelection(QRect(2, 2, 4, 2));
        QVERIFY(rotateSelection(*doc, 0, 0, false));
        QCOMPARE(doc->selection(), QRegion(3, 1, 2, 4));
        QCOMPARE(px(3, 4), R);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Girar 90° anti-horário"));
    }

    void rotateAtBorderClips()
    {
        put(0, 0, R);
        put(5, 1, R);
        doc->setSelection(QRect(0, 0, 6, 2));
        QVERIFY(rotateSelection(*doc, 0, 0, true));
        QVERIFY(QRect(0, 0, 16, 16).contains(doc->selection().boundingRect()));
        QCOMPARE(doc->selection(), QRegion(2, 0, 2, 4));
        doc->undoStack().undo();
        QCOMPARE(px(0, 0), R);
        QCOMPARE(px(5, 1), R);
    }

    void rotateByNinetyMatchesRotate()
    {
        put(0, 0, R);
        put(1, 2, B);
        put(2, 2, R);
        doc->setSelection(ell().translated(4, 5));
        doc->sprite().ensureCel(0, 0).setPixel(4, 5, B);
        Document other(std::make_unique<Sprite>(doc->sprite()));
        other.setSelection(doc->selection());
        QVERIFY(rotateSelection(other, 0, 0, true));
        QVERIFY(rotateSelectionBy(*doc, 0, 0, 90, RotateMethod::RotSprite));
        QCOMPARE(doc->sprite().cel(0, 0), other.sprite().cel(0, 0));
        QCOMPARE(doc->selection(), other.selection());
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Girar 90°"));
    }

    void rotateByAngleRotatesSelection()
    {
        for (int x = 4; x < 10; ++x)
            put(x, 7, R); // barra horizontal
        put(0, 0, B);     // fora da seleção
        const QRegion sel(4, 5, 6, 5);
        doc->setSelection(sel);
        const QImage before = doc->sprite().cel(0, 0);
        QVERIFY(rotateSelectionBy(*doc, 0, 0, 45, RotateMethod::RotSprite));
        QCOMPARE(steps(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Girar 45°"));
        QVERIFY(doc->selection() != sel);
        QVERIFY(!doc->selection().isEmpty());
        QCOMPARE(px(0, 0), B);
        QVERIFY(doc->sprite().cel(0, 0) != before);
        QCOMPARE(px(4, 7), 0u); // a ponta da barra saiu do lugar
        doc->undoStack().undo();
        QCOMPARE(doc->sprite().cel(0, 0), before);
        QCOMPARE(doc->selection(), sel);
    }

    void rotateByZeroOrLockedDoesNothing()
    {
        put(3, 3, R);
        QVERIFY(!rotateSelectionBy(*doc, 0, 0, 0, RotateMethod::RotSprite));
        doc->sprite().layer(0).locked = true;
        QVERIFY(!rotateSelectionBy(*doc, 0, 0, 30, RotateMethod::RotSprite));
        QCOMPARE(px(3, 3), R);
        QCOMPARE(steps(), 0);
    }

    void rotateWholeCelClips()
    {
        doc = std::make_unique<Document>(Sprite::create(8, 8));
        doc->sprite().ensureCel(0, 0).fill(R);
        QVERIFY(rotateSelectionBy(*doc, 0, 0, 45, RotateMethod::Nearest));
        QCOMPARE(doc->sprite().cel(0, 0).size(), QSize(8, 8));
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(px(7, 7), 0u);
        QCOMPARE(px(4, 4), R);
        QVERIFY(doc->selection().isEmpty());
    }

    void opsOnLockedLayerDoNothing()
    {
        put(1, 1, R);
        doc->sprite().layer(0).locked = true;
        QImage copied;
        QVERIFY(!deleteSelection(*doc, 0, 0));
        QVERIFY(!cutSelection(*doc, 0, 0, &copied));
        QVERIFY(!flipSelection(*doc, 0, 0, Qt::Horizontal));
        QVERIFY(!rotateSelection(*doc, 0, 0, true));
        QVERIFY(!FloatingSelection::lift(*doc, 0, 0));
        QVERIFY(!FloatingSelection::paste(*doc, 0, 0, QImage(2, 2, QImage::Format_ARGB32), {0, 0}));
        QCOMPARE(px(1, 1), R);
        QCOMPARE(steps(), 0);
    }

    void liftMoveCommitMovesPixels()
    {
        put(2, 2, R);
        doc->setSelection(QRect(2, 2, 1, 1));
        auto f = FloatingSelection::lift(*doc, 0, 0);
        QVERIFY(f);
        f->moveTo({5, 5});
        QCOMPARE(px(5, 5), R);
        QCOMPARE(px(2, 2), 0u);
        QCOMPARE(doc->selection(), QRegion(5, 5, 1, 1));
        QCOMPARE(f->rect(), QRect(5, 5, 1, 1));
        QCOMPARE(steps(), 0);
        QVERIFY(f->commit());
        QCOMPARE(steps(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Mover"));
        doc->undoStack().undo();
        QCOMPARE(px(2, 2), R);
        QCOMPARE(px(5, 5), 0u);
        QCOMPARE(doc->selection(), QRegion(2, 2, 1, 1));
        doc->undoStack().redo();
        QCOMPARE(px(5, 5), R);
        QCOMPARE(doc->selection(), QRegion(5, 5, 1, 1));
    }

    void liftWithoutMoveCommitsNothing()
    {
        put(2, 2, R);
        doc->setSelection(QRect(2, 2, 1, 1));
        auto f = FloatingSelection::lift(*doc, 0, 0);
        QVERIFY(!f->commit());
        QCOMPARE(steps(), 0);
        QCOMPARE(px(2, 2), R);
    }

    void liftOfEmptyCelIsNull() { QVERIFY(!FloatingSelection::lift(*doc, 0, 0)); }

    void movingOverPixelsKeepsThemUntilCommit()
    {
        put(5, 5, B);
        put(2, 2, R);
        doc->setSelection(QRect(2, 2, 1, 1));
        auto f = FloatingSelection::lift(*doc, 0, 0);
        f->moveTo({5, 5});
        QCOMPARE(px(5, 5), R);
        f->moveTo({8, 8});
        QCOMPARE(px(5, 5), B);
        QVERIFY(f->commit());
    }

    void contentSurvivesLeavingSprite()
    {
        put(2, 2, R);
        put(3, 2, B);
        doc->setSelection(QRect(2, 2, 2, 1));
        auto f = FloatingSelection::lift(*doc, 0, 0);
        f->moveTo({15, 2});
        QCOMPARE(px(15, 2), R);
        QCOMPARE(doc->selection(), QRegion(15, 2, 1, 1));
        f->moveTo({2, 2});
        QCOMPARE(px(3, 2), B);
        QVERIFY(!f->commit()); // voltou ao lugar: nada mudou
    }

    void cancelRestoresEverything()
    {
        put(2, 2, R);
        doc->setSelection(QRect(2, 2, 1, 1));
        auto f = FloatingSelection::lift(*doc, 0, 0);
        f->moveTo({6, 6});
        f->cancel();
        QCOMPARE(px(2, 2), R);
        QCOMPARE(px(6, 6), 0u);
        QCOMPARE(doc->selection(), QRegion(2, 2, 1, 1));
        f.reset();
        QCOMPARE(steps(), 0);
    }

    void liftWithoutSelectionMovesLayer()
    {
        put(0, 0, R);
        auto f = FloatingSelection::lift(*doc, 0, 0);
        QVERIFY(f);
        f->moveTo({3, 0});
        QVERIFY(doc->selection().isEmpty());
        QVERIFY(f->commit());
        QCOMPARE(px(3, 0), R);
        QCOMPARE(px(0, 0), 0u);
        QVERIFY(doc->selection().isEmpty());
    }

    void pasteBiggerThanSpriteClips()
    {
        QImage big(20, 20, QImage::Format_ARGB32);
        big.fill(R);
        auto f = FloatingSelection::paste(*doc, 0, 0, big, {0, 0});
        QVERIFY(f);
        QCOMPARE(px(15, 15), R);
        QVERIFY(f->commit());
        QCOMPARE(steps(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Colar"));
        QCOMPARE(doc->selection(), QRegion(0, 0, 16, 16));
        doc->undoStack().undo();
        QCOMPARE(px(15, 15), 0u);
    }

    void pasteKeepsTransparentHoles()
    {
        put(1, 1, B);
        put(0, 0, B);
        QImage img(3, 3, QImage::Format_ARGB32);
        img.fill(0);
        img.setPixel(1, 1, R);
        auto f = FloatingSelection::paste(*doc, 0, 0, img, {0, 0});
        QCOMPARE(px(1, 1), R);
        QCOMPARE(px(0, 0), B);
        f->moveTo({4, 4});
        QCOMPARE(px(1, 1), B);
        QCOMPARE(px(5, 5), R);
    }

    void destructorCommits()
    {
        put(2, 2, R);
        {
            auto f = FloatingSelection::lift(*doc, 0, 0);
            f->moveTo({4, 4});
        }
        QCOMPARE(steps(), 1);
        QCOMPARE(px(6, 6), R);
    }
    void nonRectSelectionClipsToSprite()
    {
        doc->setSelection(QRegion(-2, -2, 4, 4) + QRegion(10, 10, 9, 9));
        QCOMPARE(doc->selection(), QRegion(0, 0, 2, 2) + QRegion(10, 10, 6, 6));
    }

    void deleteOnlyInsideShape()
    {
        doc->sprite().ensureCel(0, 0).fill(R);
        doc->setSelection(ell());
        QVERIFY(deleteSelection(*doc, 0, 0));
        QCOMPARE(px(0, 1), 0u);
        QCOMPARE(px(2, 2), 0u);
        QCOMPARE(px(1, 0), R);
        QCOMPARE(px(1, 1), R);
        QCOMPARE(steps(), 1);
    }

    void copyShapeIsTransparentOutside()
    {
        doc->sprite().ensureCel(0, 0).fill(R);
        doc->setSelection(ell());
        const QImage img = copySelection(*doc, 0, 0);
        QCOMPARE(img.size(), QSize(3, 3));
        QCOMPARE(img.pixel(0, 0), R);
        QCOMPARE(img.pixel(2, 0), 0u);
    }

    void flipShapeMovesPixelsAndSelection()
    {
        const QRgb c[5] = {qRgba(1, 0, 0, 255), qRgba(2, 0, 0, 255), qRgba(3, 0, 0, 255), qRgba(4, 0, 0, 255),
                           qRgba(5, 0, 0, 255)};
        put(0, 0, c[0]);
        put(0, 1, c[1]);
        put(0, 2, c[2]);
        put(1, 2, c[3]);
        put(2, 2, c[4]);
        put(1, 0, B); // fora do L antes e depois
        doc->setSelection(ell());
        QVERIFY(flipSelection(*doc, 0, 0, Qt::Horizontal));
        QCOMPARE(px(2, 0), c[0]);
        QCOMPARE(px(2, 1), c[1]);
        QCOMPARE(px(2, 2), c[2]);
        QCOMPARE(px(1, 2), c[3]);
        QCOMPARE(px(0, 2), c[4]);
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(px(0, 1), 0u);
        QCOMPARE(px(1, 0), B);
        QCOMPARE(doc->selection(), QRegion(2, 0, 1, 3) + QRegion(0, 2, 2, 1));
        doc->undoStack().undo();
        QCOMPARE(doc->selection(), ell());
        QCOMPARE(px(0, 0), c[0]);
    }

    void rotateShapeRotatesSelection()
    {
        // ┌── : (0,0) (1,0) (2,0) (0,1) no retângulo (0,0,3,2).
        const QRegion shape = QRegion(0, 0, 3, 1) + QRegion(0, 1, 1, 1);
        for (const QPoint& p : {QPoint(0, 0), QPoint(1, 0), QPoint(2, 0), QPoint(0, 1)})
            put(p.x(), p.y(), R);
        put(2, 1, B); // fora do formato antes e depois
        doc->setSelection(shape);
        QVERIFY(rotateSelection(*doc, 0, 0, true));
        QCOMPARE(doc->selection(), QRegion(1, 0, 1, 3) + QRegion(0, 0, 1, 1));
        QCOMPARE(px(1, 2), R);
        QCOMPARE(px(0, 0), R);
        QCOMPARE(px(2, 1), B);
        QCOMPARE(px(2, 0), 0u);
    }

    void liftShapeMovesOnlyShape()
    {
        doc->sprite().ensureCel(0, 0);
        for (const QPoint& p : {QPoint(0, 0), QPoint(0, 1), QPoint(0, 2), QPoint(1, 2), QPoint(2, 2)})
            put(p.x(), p.y(), R);
        put(1, 0, B);
        doc->setSelection(ell());
        auto f = FloatingSelection::lift(*doc, 0, 0);
        QVERIFY(f);
        f->moveTo(QPoint(3, 0));
        QCOMPARE(doc->selection(), ell().translated(3, 0));
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(px(1, 0), B);
        QCOMPARE(px(3, 0), R);
        QCOMPARE(px(4, 0), 0u); // fora do L, transparente mesmo sobre o fundo vazio
        f->moveTo(QPoint(-20, 0));
        QVERIFY(doc->selection().isEmpty());
        f->moveTo(QPoint(3, 0));
        QCOMPARE(doc->selection(), ell().translated(3, 0));
        QVERIFY(f->commit());
        QCOMPARE(px(5, 2), R);
        QCOMPARE(doc->selection(), ell().translated(3, 0));
    }
};

QTEST_MAIN(TstSelection)
#include "tst_selection.moc"
