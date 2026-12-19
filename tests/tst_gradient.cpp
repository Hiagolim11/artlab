#include <QtTest>

#include "Document.h"
#include "Gradient.h"
#include "Sprite.h"

namespace {

const QRgb kBlack = qRgba(0, 0, 0, 255);
const QRgb kWhite = qRgba(255, 255, 255, 255);
const QRgb kRed = qRgba(255, 0, 0, 255);

int countSecond(double position, int size, GradientDither dither)
{
    int n = 0;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
            n += gradientColor(position, QPoint(x, y), kBlack, kWhite, dither) == kWhite ? 1 : 0;
    return n;
}

} // namespace

class TstGradient : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    Sprite& s() { return doc->sprite(); }
    QRgb px(int x, int y) { return s().cel(0, 0).isNull() ? 0u : s().cel(0, 0).pixel(x, y); }

private slots:
    void init() { doc = std::make_unique<Document>(Sprite::create(8, 4)); }

    void linearPositions()
    {
        const QPoint a(0, 0);
        const QPoint b(4, 0);
        QCOMPARE(gradientPosition({0, 0}, a, b, GradientShape::Linear), 0.0);
        QCOMPARE(gradientPosition({4, 0}, a, b, GradientShape::Linear), 1.0);
        QCOMPARE(gradientPosition({2, 0}, a, b, GradientShape::Linear), 0.5);
        QCOMPARE(gradientPosition({2, 5}, a, b, GradientShape::Linear), 0.5);
        QCOMPARE(gradientPosition({-3, 0}, a, b, GradientShape::Linear), 0.0);
        QCOMPARE(gradientPosition({3, 3}, a, a, GradientShape::Linear), 0.0);
    }

    void radialPositions()
    {
        const QPoint a(2, 2);
        const QPoint b(6, 2);
        QCOMPARE(gradientPosition({2, 6}, a, b, GradientShape::Radial), 1.0);
        QCOMPARE(gradientPosition({4, 2}, a, b, GradientShape::Radial), 0.5);
        QCOMPARE(gradientPosition({9, 9}, a, b, GradientShape::Radial), 1.0);
    }

    void bayerLevels()
    {
        QCOMPARE(countSecond(0.5, 2, GradientDither::Bayer2), 2);
        QCOMPARE(countSecond(0.25, 4, GradientDither::Bayer4), 4);
        QCOMPARE(countSecond(0.5, 8, GradientDither::Bayer8), 32);
        QCOMPARE(countSecond(0.0, 4, GradientDither::Bayer4), 0);
        QCOMPARE(countSecond(1.0, 4, GradientDither::Bayer4), 16);
        QCOMPARE(gradientColor(0.5, {0, 0}, kBlack, kWhite, GradientDither::Smooth), qRgba(128, 128, 128, 255));
    }

    void sessionFillsColorArea()
    {
        QImage& cel = s().ensureCel(0, 0);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                cel.setPixel(x, y, kRed);
        GradientOptions o;
        {
            GradientSession g(*doc, 0, 0, {5, 0}, kBlack, kWhite, o);
            QVERIFY(g.isActive());
            g.update({7, 0}, false);
            QVERIFY(g.commit());
        }
        for (int y = 0; y < 4; ++y) {
            QCOMPARE(px(0, y), kRed);
            QCOMPARE(px(3, y), kRed);
            QCOMPARE(px(5, y), kBlack);
            QCOMPARE(px(7, y), kWhite);
        }
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Degradê"));
        doc->undoStack().undo();
        QCOMPARE(px(7, 0), 0u);
        QCOMPARE(px(0, 0), kRed);
    }

    void sessionEmptyCelFillsAll()
    {
        doc = std::make_unique<Document>(Sprite::create(4, 4));
        GradientSession g(*doc, 0, 0, {0, 0}, kBlack, kWhite, GradientOptions{});
        g.update({3, 0}, false);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                QVERIFY(qAlpha(px(x, y)) == 255);
        g.cancel();
        QVERIFY(s().cel(0, 0).isNull());
    }

    void sessionRespectsSelection()
    {
        doc = std::make_unique<Document>(Sprite::create(4, 4));
        doc->setSelection(QRect(0, 0, 2, 4));
        GradientSession g(*doc, 0, 0, {0, 0}, kBlack, kWhite, GradientOptions{});
        g.update({3, 0}, false);
        QVERIFY(g.commit());
        for (int y = 0; y < 4; ++y) {
            QCOMPARE(px(0, y), kBlack);
            QCOMPARE(px(2, y), 0u);
            QCOMPARE(px(3, y), 0u);
        }
    }

    void clickWithoutDragDoesNothing()
    {
        GradientSession g(*doc, 0, 0, {2, 2}, kBlack, kWhite, GradientOptions{});
        g.update({2, 2}, false);
        QVERIFY(!g.commit());
        QCOMPARE(doc->undoStack().count(), 0);
        QVERIFY(s().cel(0, 0).isNull());
    }

    void inactiveCases()
    {
        QVERIFY(!GradientSession(*doc, 0, 0, {8, 0}, kBlack, kWhite, GradientOptions{}).isActive());
        QVERIFY(!GradientSession(*doc, 0, 0, {-1, 2}, kBlack, kWhite, GradientOptions{}).isActive());
        s().layer(0).locked = true;
        QVERIFY(!GradientSession(*doc, 0, 0, {1, 1}, kBlack, kWhite, GradientOptions{}).isActive());
    }
};

QTEST_MAIN(TstGradient)
#include "tst_gradient.moc"
