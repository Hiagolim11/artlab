#include <QtTest>

#include <QColor>

#include "ColorRamp.h"

namespace {

RampOptions ramp(QRgb base, int count = 5, int hue = 20)
{
    RampOptions o;
    o.base = base;
    o.count = count;
    o.hueShift = hue;
    return o;
}

int hueOf(QRgb c)
{
    return QColor::fromRgb(c).hslHue();
}

// Distância entre matizes no círculo (0–180).
int hueDistance(int a, int b)
{
    const int d = std::abs(a - b) % 360;
    return std::min(d, 360 - d);
}

} // namespace

class TstColorRamp : public QObject
{
    Q_OBJECT

private slots:
    void baseInTheMiddle()
    {
        const QRgb base = qRgb(200, 60, 60);
        const QList<QRgb> five = colorRamp(ramp(base));
        QCOMPARE(five.size(), 5);
        QCOMPARE(five.at(2), base);
        QCOMPARE(colorRamp(ramp(base, 4)).size(), 4);
        for (QRgb c : five)
            QCOMPARE(qAlpha(c), 255);
    }

    void lightnessRises()
    {
        const QList<QRgb> r = colorRamp(ramp(qRgb(40, 120, 200), 7));
        for (qsizetype i = 1; i < r.size(); ++i)
            QVERIFY2(QColor::fromRgb(r.at(i)).lightness() > QColor::fromRgb(r.at(i - 1)).lightness(), qPrintable(QString::number(i)));
        for (QRgb base : {qRgb(0, 0, 0), qRgb(255, 255, 255)}) {
            const QList<QRgb> edge = colorRamp(ramp(base));
            QCOMPARE(edge.size(), 5);
            for (qsizetype i = 1; i < edge.size(); ++i)
                QVERIFY(QColor::fromRgb(edge.at(i)).lightness() >= QColor::fromRgb(edge.at(i - 1)).lightness());
        }
    }

    void hueShiftsCoolAndWarm()
    {
        const QList<QRgb> r = colorRamp(ramp(qRgb(255, 0, 0), 5, 30));
        QVERIFY2(hueDistance(hueOf(r.first()), 330) <= 1, qPrintable(QString::number(hueOf(r.first()))));
        QVERIFY2(hueDistance(hueOf(r.last()), 30) <= 1, qPrintable(QString::number(hueOf(r.last()))));
        const QList<QRgb> none = colorRamp(ramp(qRgb(255, 0, 0), 5, 0));
        for (QRgb c : none)
            QVERIFY(hueDistance(hueOf(c), 0) <= 1);
    }

    void hueStopsAtTarget()
    {
        const QRgb base = QColor::fromHsl(235, 200, 128).rgb();
        const QList<QRgb> r = colorRamp(ramp(base, 5, 30));
        QVERIFY2(hueDistance(hueOf(r.first()), 240) <= 1, qPrintable(QString::number(hueOf(r.first()))));
    }

    void grayStaysGray()
    {
        for (QRgb c : colorRamp(ramp(qRgb(128, 128, 128), 6, 45))) {
            QCOMPARE(qRed(c), qGreen(c));
            QCOMPARE(qGreen(c), qBlue(c));
        }
    }

    void countClamped()
    {
        QCOMPARE(colorRamp(ramp(qRgb(10, 200, 30), 1)).size(), 2);
        QCOMPARE(colorRamp(ramp(qRgb(10, 200, 30), 40)).size(), 16);
    }
};

QTEST_MAIN(TstColorRamp)
#include "tst_colorramp.moc"
