#include <QtTest>

#include <QBuffer>
#include <QImageReader>
#include <QRandomGenerator>
#include <QTemporaryDir>

#include <cstdlib>

#include "Export.h"
#include "GifEncoder.h"
#include "Sprite.h"

namespace {
QImage solid(QSize size, QRgb c)
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(c);
    return img;
}

struct Decoded
{
    QList<QImage> images;
    QList<int> delays;
    int loopCount = 0;
    int imageCount = 0;
};

Decoded decode(QByteArray bytes)
{
    Decoded d;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "gif");
    d.imageCount = reader.imageCount();
    d.loopCount = reader.loopCount();
    while (true) {
        const QImage img = reader.read();
        if (img.isNull())
            break;
        d.images.append(img.convertToFormat(QImage::Format_ARGB32));
        d.delays.append(reader.nextImageDelay());
    }
    return d;
}
} // namespace

class TstGif : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;

private slots:
    void initTestCase()
    {
        QVERIFY(QImageReader::supportedImageFormats().contains("gif"));
    }

    void delayRounding()
    {
        QCOMPARE(gifDelayCentiseconds(100), 10);
        QCOMPARE(gifDelayCentiseconds(15), 2);
        QCOMPARE(gifDelayCentiseconds(4), 1);
        QCOMPARE(gifDelayCentiseconds(0), 1);
        QCOMPARE(gifDelayCentiseconds(60000), 6000);
        QCOMPARE(gifDelayCentiseconds(10'000'000), 65535);
    }

    void roundTripFramesAndDelays()
    {
        const QRgb colors[3] = {qRgb(255, 0, 0), qRgb(0, 255, 0), qRgb(0, 0, 255)};
        const int durations[3] = {100, 250, 30};
        QList<GifFrame> frames;
        for (int i = 0; i < 3; ++i) {
            QImage img = solid(QSize(4, 4), colors[i]);
            img.setPixel(3, 3, qRgb(10, 20, 30));
            frames.append(GifFrame{img, durations[i]});
        }
        const QByteArray gif = encodeGif(frames);
        QVERIFY(gif.startsWith("GIF89a"));
        QVERIFY(gif.endsWith(';'));
        const Decoded d = decode(gif);
        QCOMPARE(d.imageCount, 3);
        QCOMPARE(d.images.size(), 3);
        QCOMPARE(d.delays, (QList<int>{100, 250, 30}));
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(d.images.at(i).size(), QSize(4, 4));
            QCOMPARE(d.images.at(i).pixel(0, 0), colors[i]);
            QCOMPARE(d.images.at(i).pixel(3, 3), qRgb(10, 20, 30));
        }
    }

    void loopsForever()
    {
        const Decoded d = decode(encodeGif({GifFrame{solid(QSize(2, 2), qRgb(1, 2, 3)), 100},
                                            GifFrame{solid(QSize(2, 2), qRgb(4, 5, 6)), 100}}));
        QCOMPARE(d.loopCount, -1);
    }

    void transparencyKept()
    {
        QImage first = solid(QSize(3, 1), qRgb(200, 100, 50));
        QImage second(QSize(3, 1), QImage::Format_ARGB32);
        second.setPixel(0, 0, qRgba(255, 255, 255, 0));
        second.setPixel(1, 0, qRgba(90, 90, 90, 100));
        second.setPixel(2, 0, qRgba(10, 200, 30, 200));
        const Decoded d = decode(encodeGif({GifFrame{first, 100}, GifFrame{second, 100}}));
        QCOMPARE(d.images.size(), 2);
        // O quadro anterior é limpo (descarte 2): os pixels transparentes ficam transparentes.
        QCOMPARE(qAlpha(d.images.at(1).pixel(0, 0)), 0);
        QCOMPARE(qAlpha(d.images.at(1).pixel(1, 0)), 0);
        QCOMPARE(d.images.at(1).pixel(2, 0), qRgb(10, 200, 30));
        QCOMPARE(d.images.at(0).pixel(1, 0), qRgb(200, 100, 50));
    }

    void singleFrame()
    {
        QImage img = solid(QSize(5, 3), qRgb(7, 8, 9));
        img.setPixel(4, 2, qRgb(250, 0, 250));
        const Decoded d = decode(encodeGif({GifFrame{img, 60000}}));
        QCOMPARE(d.images.size(), 1);
        QCOMPARE(d.images.at(0).pixel(0, 0), qRgb(7, 8, 9));
        QCOMPARE(d.images.at(0).pixel(4, 2), qRgb(250, 0, 250));
    }

    void allTransparentFrame()
    {
        const Decoded d = decode(encodeGif({GifFrame{solid(QSize(4, 4), 0), 100}}));
        QCOMPARE(d.images.size(), 1);
        QCOMPARE(qAlpha(d.images.at(0).pixel(2, 2)), 0);
    }

    void manyColorsQuantized()
    {
        QImage img(64, 64, QImage::Format_ARGB32);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                img.setPixel(x, y, qRgb(x * 4, y * 4, (x + y) * 2));
        const Decoded d = decode(encodeGif({GifFrame{img, 100}}));
        QCOMPARE(d.images.size(), 1);
        int worst = 0;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) {
                const QRgb a = img.pixel(x, y);
                const QRgb b = d.images.at(0).pixel(x, y);
                QCOMPARE(qAlpha(b), 255);
                worst = std::max({worst, std::abs(qRed(a) - qRed(b)), std::abs(qGreen(a) - qGreen(b)),
                                  std::abs(qBlue(a) - qBlue(b))});
            }
        QVERIFY2(worst <= 24, qPrintable(QString::number(worst)));
    }

    void largeFrameLzwResets()
    {
        QList<QRgb> palette;
        for (int i = 0; i < 200; ++i)
            palette.append(qRgb(i, 255 - i, (i * 7) % 256));
        QImage img(300, 300, QImage::Format_ARGB32);
        QRandomGenerator rng(42);
        for (int y = 0; y < 300; ++y)
            for (int x = 0; x < 300; ++x)
                img.setPixel(x, y, palette.at(int(rng.bounded(200))));
        const Decoded d = decode(encodeGif({GifFrame{img, 100}}));
        QCOMPARE(d.images.size(), 1);
        QCOMPARE(d.images.at(0), img);
    }

    void mismatchedSizesGiveEmpty()
    {
        QVERIFY(encodeGif({}).isEmpty());
        QVERIFY(encodeGif({GifFrame{solid(QSize(4, 4), 0), 100}, GifFrame{solid(QSize(5, 5), 0), 100}}).isEmpty());
    }

    void exportGifUsesRangeAndScale()
    {
        auto s = Sprite::create(4, 2);
        s->frame(0).durationMs = 100;
        s->addFrame(200);
        s->addFrame(300);
        const QRgb colors[3] = {qRgb(255, 0, 0), qRgb(0, 255, 0), qRgb(0, 0, 255)};
        for (int f = 0; f < 3; ++f)
            s->ensureCel(0, f).setPixel(0, 0, colors[f]);
        ExportOptions o;
        o.scale = 2;
        o.firstFrame = 1;
        o.lastFrame = 2;
        const QString path = dir.filePath(QStringLiteral("a.gif"));
        QString error;
        QVERIFY2(exportGif(*s, path, o, &error), qPrintable(error));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const Decoded d = decode(file.readAll());
        QCOMPARE(d.images.size(), 2);
        QCOMPARE(d.images.at(0).size(), QSize(8, 4));
        QCOMPARE(d.images.at(0).pixel(1, 1), qRgb(0, 255, 0));
        QCOMPARE(qAlpha(d.images.at(0).pixel(2, 0)), 0);
        QCOMPARE(d.images.at(1).pixel(0, 0), qRgb(0, 0, 255));
        QCOMPARE(d.delays, (QList<int>{200, 300}));
    }

    void exportGifMissingDirFails()
    {
        auto s = Sprite::create(4, 2);
        QString error;
        QVERIFY(!exportGif(*s, dir.filePath(QStringLiteral("nada/a.gif")), ExportOptions{}, &error));
        QVERIFY2(error.contains(QStringLiteral("a.gif")), qPrintable(error));
    }
};

QTEST_MAIN(TstGif)
#include "tst_gif.moc"
