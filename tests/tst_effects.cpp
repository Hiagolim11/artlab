#include "Effects.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QPainter>
#include <QSet>
#include <QTest>

namespace {

const QSize kArea(600, 400);
const QRectF kSprite(200, 120, 200, 160);
const QRgb kSentinel = qRgb(0x12, 0x34, 0x56);

Theme theme(const char* id)
{
    std::optional<Theme> t = loadTheme(QStringLiteral(":/themes/") + QLatin1String(id), nullptr);
    Q_ASSERT(t);
    return *t;
}

Theme criptaWith(const QList<EffectSpec>& effects)
{
    Theme t = theme("cripta");
    t.effects = effects;
    return t;
}

EffectSpec spec(const char* type)
{
    return EffectSpec{QLatin1String(type), QJsonObject{}};
}

QImage render(const Backdrop& b, double t, QSize size = kArea, QRectF sprite = kSprite, qreal dpr = 1.0)
{
    QImage img(QSize(qRound(size.width() * dpr), qRound(size.height() * dpr)), QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(kSentinel);
    QPainter p(&img);
    b.paint(p, QRect(QPoint(0, 0), size), sprite, t);
    p.end();
    return img;
}

Backdrop backdrop(const Theme& t, EffectsLevel level)
{
    Backdrop b;
    b.setTheme(t);
    b.setLevel(level);
    return b;
}

} // namespace

class TestEffects : public QObject
{
    Q_OBJECT
private slots:
    void plainBackdrop()
    {
        Backdrop b;
        QVERIFY(!b.hasTheme());
        QVERIFY(!b.animates());
        const QImage img = render(b, 0.0, kArea, QRectF());
        for (int y = 0; y < img.height(); y += 37)
            for (int x = 0; x < img.width(); x += 41)
                QCOMPARE(img.pixel(x, y), qRgb(0x20, 0x20, 0x20));
    }

    void neverPaintsInsideSprite_data()
    {
        QTest::addColumn<QString>("id");
        QTest::newRow("cripta") << QStringLiteral("cripta");
        QTest::newRow("grimorio") << QStringLiteral("grimorio");
    }

    void neverPaintsInsideSprite()
    {
        QFETCH(QString, id);
        const Backdrop b = backdrop(theme(qPrintable(id)), EffectsLevel::Full);
        for (double t : {0.0, 1.3, 2.9}) {
            const QImage img = render(b, t);
            const QRect inside = kSprite.toAlignedRect();
            for (int y = inside.top(); y <= inside.bottom(); ++y)
                for (int x = inside.left(); x <= inside.right(); ++x)
                    if (img.pixel(x, y) != kSentinel)
                        QFAIL(qPrintable(QStringLiteral("pixel (%1,%2) pintado em t=%3").arg(x).arg(y).arg(t)));
            QVERIFY(img.pixel(5, 5) != kSentinel); // fora do sprite o fundo foi pintado
        }
    }

    void sameTimeSameImage()
    {
        const Backdrop a = backdrop(theme("cripta"), EffectsLevel::Full);
        const Backdrop b = backdrop(theme("cripta"), EffectsLevel::Full);
        QCOMPARE(render(a, 2.0), render(b, 2.0));
        const Backdrop g = backdrop(theme("grimorio"), EffectsLevel::Full);
        QCOMPARE(render(g, 1.7), render(g, 1.7));
    }

    void fullAnimates()
    {
        for (const char* id : {"cripta", "grimorio"}) {
            const Backdrop b = backdrop(theme(id), EffectsLevel::Full);
            QVERIFY(b.animates());
            QVERIFY2(render(b, 0.0) != render(b, 0.5), id);
        }
    }

    void offIsFrozen()
    {
        for (const char* id : {"cripta", "grimorio"}) {
            const Backdrop b = backdrop(theme(id), EffectsLevel::Off);
            QVERIFY(!b.animates());
            QCOMPARE(render(b, 0.0), render(b, 3.7));
        }
    }

    void reducedHasNoParticles()
    {
        const Backdrop embers = backdrop(criptaWith({spec("embers")}), EffectsLevel::Reduced);
        const Backdrop none = backdrop(criptaWith({}), EffectsLevel::Reduced);
        QVERIFY(!embers.animates());
        QCOMPARE(render(embers, 1.0), render(none, 1.0));
        QCOMPARE(render(embers, 2.4), render(none, 2.4));
    }

    void reducedStillGlows()
    {
        EffectSpec torch = spec("torch");
        torch.params.insert(QStringLiteral("x"), 0.1);
        torch.params.insert(QStringLiteral("y"), 0.3);
        const Backdrop b = backdrop(criptaWith({torch}), EffectsLevel::Reduced);
        QVERIFY(b.animates());
        QVERIFY(render(b, 0.0) != render(b, 0.8));
    }

    void reducedStopsChains()
    {
        EffectSpec chain = spec("chain");
        chain.params.insert(QStringLiteral("x"), 0.1);
        const Backdrop b = backdrop(criptaWith({chain}), EffectsLevel::Reduced);
        QVERIFY(!b.animates());
        QCOMPARE(render(b, 0.0), render(b, 0.8));
        const Backdrop full = backdrop(criptaWith({chain}), EffectsLevel::Full);
        QVERIFY(full.animates());
        QVERIFY(render(full, 0.0) != render(full, 0.8));
    }

    void unknownEffectIgnored()
    {
        QVERIFY(!isKnownEffect(QStringLiteral("dragao")));
        QVERIFY(isKnownEffect(QStringLiteral("goldFrame")));
        const Backdrop b = backdrop(criptaWith({spec("dragao")}), EffectsLevel::Full);
        const Backdrop none = backdrop(criptaWith({}), EffectsLevel::Full);
        QVERIFY(!b.animates());
        QCOMPARE(render(b, 1.0), render(none, 1.0));
    }

    void spriteCoveringAreaPaintsNothing()
    {
        const Backdrop b = backdrop(theme("grimorio"), EffectsLevel::Full);
        const QImage img = render(b, 1.0, kArea, QRectF(-10, -10, 700, 500));
        QImage expected(kArea, QImage::Format_ARGB32_Premultiplied);
        expected.fill(kSentinel);
        QCOMPARE(img, expected);
    }

    void fractionalDprHasNoBlend()
    {
        const Theme t = criptaWith({});
        QSet<QRgb> tileColors;
        const QImage tile = t.backdrop;
        for (int y = 0; y < tile.height(); ++y)
            for (int x = 0; x < tile.width(); ++x)
                tileColors.insert(tile.pixel(x, y));
        const Backdrop b = backdrop(t, EffectsLevel::Full);
        const QImage img = render(b, 0.0, QSize(300, 200), QRectF(), 1.5);
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (!tileColors.contains(img.pixel(x, y)))
                    QFAIL(qPrintable(QStringLiteral("cor misturada em (%1,%2)").arg(x).arg(y)));
    }

    void saveSamples()
    {
        const QString dir = qEnvironmentVariable("ARTLAB_SCREENSHOT_DIR");
        if (dir.isEmpty())
            QSKIP("defina ARTLAB_SCREENSHOT_DIR=<pasta> para gravar amostras dos fundos");
        for (const char* id : {"cripta", "grimorio"}) {
            const Backdrop b = backdrop(theme(id), EffectsLevel::Full);
            QImage img(1000, 650, QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::white);
            QPainter p(&img);
            b.paint(p, img.rect(), QRectF(350, 175, 300, 300), 1.1);
            p.end();
            QVERIFY(img.save(dir + QStringLiteral("/fundo-%1.png").arg(QLatin1String(id))));
        }
    }

    void paintIsFast()
    {
        if (QLibraryInfo::isDebugBuild())
            QSKIP("medida de tempo só com o Qt de release");
        for (const char* id : {"cripta", "grimorio"}) {
            const Backdrop b = backdrop(theme(id), EffectsLevel::Full);
            QImage img(1000, 650, QImage::Format_ARGB32_Premultiplied);
            const QRectF sprite(350, 175, 300, 300);
            {
                QPainter p(&img);
                b.paint(p, img.rect(), sprite, 0.0); // aquece o cache
            }
            QElapsedTimer timer;
            timer.start();
            for (int i = 0; i < 30; ++i) {
                QPainter p(&img);
                b.paint(p, img.rect(), sprite, i / 30.0);
            }
            const double ms = timer.nsecsElapsed() / 1e6 / 30.0;
            QVERIFY2(ms < 8.0, qPrintable(QStringLiteral("%1: %2 ms por quadro").arg(QLatin1String(id)).arg(ms)));
        }
    }
};

QTEST_MAIN(TestEffects)
#include "tst_effects.moc"
