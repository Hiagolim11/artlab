#include <QtTest>

#include <QSet>
#include <QTransform>

#include "Rotate.h"

class TstRotate : public QObject
{
    Q_OBJECT
    const QRgb W = qRgba(255, 255, 255, 255);
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

    static QImage filled(int w, int h, QRgb c)
    {
        QImage img(w, h, QImage::Format_ARGB32);
        img.fill(c);
        return img;
    }

    // Arte com degraus e duas cores: um losango vermelho com borda azul num fundo transparente.
    QImage stairs() const
    {
        QImage img = filled(12, 12, 0);
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 12; ++x) {
                const int d = std::abs(x - 6) + std::abs(y - 6);
                if (d < 4)
                    img.setPixel(x, y, R);
                else if (d < 6)
                    img.setPixel(x, y, B);
            }
        return img;
    }

    static QSet<QRgb> colorsOf(const QImage& img)
    {
        QSet<QRgb> set;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) {
                const QRgb c = img.pixel(x, y);
                set.insert(qAlpha(c) == 0 ? 0u : c);
            }
        return set;
    }

private slots:
    void scale2xCorner()
    {
        QImage img = filled(3, 3, W);
        img.setPixel(1, 0, R); // acima do centro
        img.setPixel(0, 1, R); // à esquerda do centro
        const QImage big = scale2x(img);
        QCOMPARE(big.size(), QSize(6, 6));
        QCOMPARE(big.pixel(2, 2), R); // canto de cima à esquerda do centro
        QCOMPARE(big.pixel(3, 2), W);
        QCOMPARE(big.pixel(2, 3), W);
        QCOMPARE(big.pixel(3, 3), W);
    }

    void scale2xSinglePixel()
    {
        const QImage big = scale2x(filled(1, 1, R));
        QCOMPARE(big.size(), QSize(2, 2));
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 2; ++x)
                QCOMPARE(big.pixel(x, y), R);
    }

    void rightAnglesExact()
    {
        QImage img = stairs().copy(0, 0, 7, 4);
        img.setPixel(0, 0, W);
        for (RotateMethod m : {RotateMethod::RotSprite, RotateMethod::Nearest}) {
            QPoint offset(9, 9);
            QCOMPARE(rotatedImage(img, 0, m, &offset), img);
            QCOMPARE(offset, QPoint(0, 0));
            QCOMPARE(rotatedImage(img, 180, m, &offset), img.mirrored(true, true));
            QCOMPARE(offset, QPoint(0, 0));
            QCOMPARE(rotatedImage(img, -180, m, &offset), img.mirrored(true, true));
            QCOMPARE(rotatedImage(img, 90, m, &offset), img.transformed(QTransform().rotate(90)));
            QCOMPARE(offset, QPoint((7 - 4) / 2, (4 - 7) / 2));
            QCOMPARE(rotatedImage(img, -90, m, &offset), img.transformed(QTransform().rotate(-90)));
            QCOMPARE(offset, QPoint((7 - 4) / 2, (4 - 7) / 2));
        }
    }

    void sizeAt45()
    {
        QPoint offset;
        const QImage out = rotatedImage(filled(10, 4, R), 45, RotateMethod::RotSprite, &offset);
        QCOMPARE(out.size(), QSize(10, 10));
        QCOMPARE(offset, QPoint(0, -3));
    }

    void noNewColors()
    {
        for (RotateMethod m : {RotateMethod::RotSprite, RotateMethod::Nearest}) {
            const QSet<QRgb> colors = colorsOf(rotatedImage(stairs(), 30, m));
            QVERIFY(colors.contains(R));
            QVERIFY(colors.contains(B));
            QVERIFY((colors - QSet<QRgb>{0u, R, B}).isEmpty());
        }
    }

    void methodsDiffer()
    {
        QCOMPARE(rotatedImage(stairs(), 30, RotateMethod::RotSprite).size(),
                 rotatedImage(stairs(), 30, RotateMethod::Nearest).size());
        QVERIFY(rotatedImage(stairs(), 30, RotateMethod::RotSprite) != rotatedImage(stairs(), 30, RotateMethod::Nearest));
    }
};

QTEST_MAIN(TstRotate)
#include "tst_rotate.moc"
