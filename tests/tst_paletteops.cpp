#include <QtTest>

#include "Document.h"
#include "PaletteOps.h"
#include "Sprite.h"

class TstPaletteOps : public QObject
{
    Q_OBJECT
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

private slots:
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
};

QTEST_MAIN(TstPaletteOps)
#include "tst_paletteops.moc"
