#include <QtTest>

#include "Document.h"
#include "Sprite.h"
#include "StudioOps.h"

namespace {

QImage blank(int w, int h)
{
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    return img;
}

void fillRect(QImage& img, const QRect& r, QRgb c)
{
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x)
            img.setPixel(x, y, c);
}

QImage solid(int w, int h, QRgb c)
{
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(c);
    return img;
}

} // namespace

class TstStudioOps : public QObject
{
    Q_OBJECT

private slots:
    void cropAtEdgeRoundTrip()
    {
        QImage base = blank(80, 80);
        fillRect(base, QRect(QPoint(0, 50), QPoint(19, 79)), qRgba(200, 30, 30, 255));
        base.setPixel(5, 60, qRgba(10, 200, 10, 255));
        const QRect character = characterBounds(base);
        QCOMPARE(character, QRect(QPoint(0, 50), QPoint(19, 79)));
        const QRect r = aiCropRect(base);
        QVERIFY(!r.isNull());
        QVERIFY(r.contains(character));
        QVERIFY(r.width() <= 256 && r.height() <= 256);
        const QImage cropped = cropPadded(base, r);
        QCOMPARE(cropped.size(), r.size());
        QCOMPARE(placeResult(cropped, r, QSize(80, 80)), base);
    }

    void cropLargeSpriteSmallCharacter()
    {
        QImage base = blank(300, 200);
        fillRect(base, QRect(130, 70, 40, 60), qRgba(0, 0, 255, 255));
        const QRect r = aiCropRect(base);
        QVERIFY(!r.isNull());
        QVERIFY(r.width() <= 256 && r.height() <= 256);
        QVERIFY(r.contains(QRect(130, 70, 40, 60)));
        // Margem de 25% do maior lado (60 → 15) em cada lado.
        QCOMPARE(r, QRect(130 - 15, 70 - 15, 40 + 30, 60 + 30));
    }

    void cropMarginShrinksToFit()
    {
        QImage base = blank(400, 400);
        fillRect(base, QRect(10, 10, 240, 20), qRgba(0, 0, 255, 255));
        const QRect r = aiCropRect(base);
        QVERIFY(!r.isNull());
        QVERIFY(r.width() <= 256 && r.height() <= 256);
        QVERIFY(r.contains(QRect(10, 10, 240, 20)));
    }

    void cropTooBig()
    {
        QImage wide = blank(300, 20);
        fillRect(wide, QRect(10, 5, 260, 10), qRgba(0, 0, 255, 255));
        QVERIFY(aiCropRect(wide).isNull());
        QVERIFY(aiCropRect(blank(64, 64)).isNull());
        QVERIFY(characterBounds(blank(8, 8)).isNull());
    }

    void cropPaddedOutsideIsTransparent()
    {
        const QImage img = solid(4, 4, qRgba(1, 2, 3, 255));
        const QImage c = cropPadded(img, QRect(-2, -2, 4, 4));
        QCOMPARE(c.size(), QSize(4, 4));
        QCOMPARE(qAlpha(c.pixel(0, 0)), 0);
        QCOMPARE(c.pixel(2, 2), qRgba(1, 2, 3, 255));
    }

    void placeResultCentersDifferentSize()
    {
        QImage result = blank(10, 10);
        result.setPixel(0, 0, qRgba(9, 9, 9, 255));
        const QImage placed = placeResult(result, QRect(5, 5, 20, 20), QSize(40, 40));
        QCOMPARE(placed.size(), QSize(40, 40));
        QCOMPARE(placed.pixel(10, 10), qRgba(9, 9, 9, 255));
        QCOMPARE(qAlpha(placed.pixel(5, 5)), 0);
    }

    void placeResultCutsOutside()
    {
        const QImage result = solid(8, 8, qRgba(5, 5, 5, 255));
        const QImage placed = placeResult(result, QRect(-4, -4, 8, 8), QSize(10, 10));
        QCOMPARE(placed.size(), QSize(10, 10));
        QCOMPARE(placed.pixel(0, 0), qRgba(5, 5, 5, 255));
        QCOMPARE(qAlpha(placed.pixel(4, 4)), 0);
    }

    void snapsToPalette()
    {
        QImage img = blank(2, 1);
        img.setPixel(0, 0, qRgba(250, 10, 10, 200));
        img.setPixel(1, 0, qRgba(250, 10, 10, 100));
        const QImage out = snapToPalette(img, {qRgb(0, 0, 0), qRgb(255, 0, 0)});
        QCOMPARE(out.pixel(0, 0), qRgba(255, 0, 0, 255));
        QCOMPARE(qAlpha(out.pixel(1, 0)), 0);
        const QImage alphaOnly = snapToPalette(img, {});
        QCOMPARE(alphaOnly.pixel(0, 0), qRgba(250, 10, 10, 255));
        QCOMPARE(qAlpha(alphaOnly.pixel(1, 0)), 0);
    }

    void tagNames()
    {
        QCOMPARE(studioTagName(QStringLiteral("Correr rápido"), {}), QStringLiteral("correr_rapido"));
        std::vector<FrameTag> tags{FrameTag{QStringLiteral("andar"), 0, 1}};
        QCOMPARE(studioTagName(QStringLiteral("andar"), tags), QStringLiteral("andar_2"));
        tags.push_back(FrameTag{QStringLiteral("andar_2"), 2, 3});
        QCOMPARE(studioTagName(QStringLiteral("Andar"), tags), QStringLiteral("andar_3"));
        QCOMPARE(studioTagName(QString(), {}), QStringLiteral("animacao"));
        QCOMPARE(studioTagName(QStringLiteral("!!!"), {}), QStringLiteral("animacao"));
        QVERIFY(studioTagName(QString(50, QLatin1Char('a')), {}).size() <= 32);
    }

    void studioBaseSkipsReference()
    {
        auto sp = Sprite::create(4, 4);
        sp->ensureCel(0, 0).setPixel(1, 1, qRgba(0, 255, 0, 255));
        const int ref = sp->addLayer(QStringLiteral("Ref"));
        sp->layer(ref).referenceImage = solid(4, 4, qRgba(255, 0, 0, 255));
        const QImage base = studioBaseImage(*sp, 0);
        QCOMPARE(base.pixel(1, 1), qRgba(0, 255, 0, 255));
        QCOMPARE(qAlpha(base.pixel(0, 0)), 0);
    }

    void addsFramesLayerTagAndOneUndo()
    {
        auto sp = Sprite::create(4, 4);
        sp->addFrame(100);
        sp->ensureCel(0, 0).fill(qRgba(1, 1, 1, 255));
        sp->ensureCel(0, 1).fill(qRgba(2, 2, 2, 255));
        Document doc(std::move(sp));
        const QImage f0 = doc.sprite().cel(0, 0).copy();
        const QImage f1 = doc.sprite().cel(0, 1).copy();

        StudioTake take;
        take.name = QStringLiteral("andar");
        take.frameMs = 120;
        take.frames = {solid(4, 4, qRgba(10, 0, 0, 255)), solid(4, 4, qRgba(20, 0, 0, 255)),
                       solid(4, 4, qRgba(30, 0, 0, 255))};
        QString tag;
        const int first = addTakeToProject(doc, take, 0, &tag);
        QCOMPARE(first, 2);
        QCOMPARE(tag, QStringLiteral("andar"));
        const Sprite& s = doc.sprite();
        QCOMPARE(s.frameCount(), 5);
        QCOMPARE(s.layerCount(), 1);
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(s.cel(0, 2 + i), take.frames[size_t(i)]);
            QCOMPARE(s.frame(2 + i).durationMs, 120);
        }
        QCOMPARE(s.cel(0, 0), f0);
        QCOMPARE(s.cel(0, 1), f1);
        QCOMPARE(s.frame(0).durationMs, 100);
        QCOMPARE(int(s.tags().size()), 1);
        QCOMPARE(s.tags()[0].name, QStringLiteral("andar"));
        QCOMPARE(s.tags()[0].from, 2);
        QCOMPARE(s.tags()[0].to, 4);
        QCOMPARE(doc.undoStack().count(), 1);
        QCOMPARE(doc.undoStack().undoText(), QStringLiteral("Adicionar animação 'andar'"));
        doc.undoStack().undo();
        QCOMPARE(doc.sprite().frameCount(), 2);
        QVERIFY(doc.sprite().tags().empty());
    }

    void usesNewLayerWhenCurrentIsGroupOrReference()
    {
        auto sp = Sprite::create(4, 4);
        sp->ensureCel(0, 0).fill(qRgba(1, 1, 1, 255));
        const int ref = sp->addLayer(QStringLiteral("Ref"));
        sp->layer(ref).referenceImage = solid(4, 4, qRgba(255, 0, 0, 255));
        Document doc(std::move(sp));
        StudioTake take;
        take.name = QStringLiteral("pular");
        take.frames = {solid(4, 4, qRgba(10, 0, 0, 255)), solid(4, 4, qRgba(20, 0, 0, 255))};
        QString tag;
        QCOMPARE(addTakeToProject(doc, take, ref, &tag), 1);
        const Sprite& s = doc.sprite();
        QCOMPARE(s.layerCount(), 3);
        QCOMPARE(s.layer(2).name, QStringLiteral("Animação"));
        QCOMPARE(s.cel(2, 1), take.frames[0]);
        QCOMPARE(s.cel(2, 2), take.frames[1]);
        QVERIFY(s.cel(2, 0).isNull());
        QVERIFY(s.cel(0, 1).isNull());
        QVERIFY(s.layer(ref).isReference());
    }

    void refusesWrongSizeOrTooManyFrames()
    {
        Document doc(Sprite::create(4, 4));
        StudioTake take;
        take.frames = {solid(5, 5, qRgba(1, 0, 0, 255))};
        QString tag;
        QCOMPARE(addTakeToProject(doc, take, 0, &tag), -1);
        take.frames.clear();
        QCOMPARE(addTakeToProject(doc, take, 0, &tag), -1);
        QCOMPARE(doc.undoStack().count(), 0);
        QCOMPARE(doc.sprite().frameCount(), 1);
    }
};

QTEST_GUILESS_MAIN(TstStudioOps)
#include "tst_studioops.moc"
