#include <QtTest>

#include <QElapsedTimer>

#include "AnimationPlayer.h"
#include "Composite.h"
#include "Playback.h"
#include "Sprite.h"

class TstPlayback : public QObject
{
    Q_OBJECT
    qint64 t = 0;

    void fakeClock(AnimationPlayer& p)
    {
        t = 0;
        p.clock = [this] { return t; };
    }

private slots:
    void startsAndFrameAt()
    {
        const QList<int> d{100, 200, 100};
        QCOMPARE(frameStartMs(d, 0), 0);
        QCOMPARE(frameStartMs(d, 2), 300);
        QCOMPARE(frameAtMs(d, 0, true), 0);
        QCOMPARE(frameAtMs(d, 99, true), 0);
        QCOMPARE(frameAtMs(d, 100, true), 1);
        QCOMPARE(frameAtMs(d, 299, true), 1);
        QCOMPARE(frameAtMs(d, 300, true), 2);
        QCOMPARE(frameAtMs(d, 399, true), 2);
    }

    void loopWraps()
    {
        const QList<int> d{100, 200, 100};
        QCOMPARE(frameAtMs(d, 400, true), 0);
        QCOMPARE(frameAtMs(d, 450, true), 0);
        QCOMPARE(frameAtMs(d, 500, true), 1);
        QCOMPARE(frameAtMs(d, 400, false), 2);
        QCOMPARE(frameAtMs(d, -5, true), 0);
        QCOMPARE(frameAtMs({}, 50, true), 0);
    }

    void frameDurationsFromSprite()
    {
        auto s = Sprite::create(2, 2);
        s->addFrame(40);
        QCOMPARE(frameDurations(*s), (QList<int>{100, 40}));
    }

    void playerAdvancesWithClock()
    {
        AnimationPlayer p;
        fakeClock(p);
        p.setDurations({100, 100, 100});
        QSignalSpy frames(&p, &AnimationPlayer::frameChanged);
        QSignalSpy playing(&p, &AnimationPlayer::playingChanged);
        p.play();
        QVERIFY(p.isPlaying());
        QCOMPARE(playing.count(), 1);
        t = 150;
        p.tick();
        QCOMPARE(p.frame(), 1);
        QCOMPARE(frames.count(), 1);
        p.tick();
        QCOMPARE(frames.count(), 1);
        t = 320;
        p.tick();
        QCOMPARE(p.frame(), 0);
        p.toggle();
        QVERIFY(!p.isPlaying());
        t = 450;
        p.tick();
        QCOMPARE(p.frame(), 0);
    }

    void playStartsFromCurrentFrame()
    {
        AnimationPlayer p;
        fakeClock(p);
        p.setDurations({100, 100, 100});
        p.setFrame(1);
        t = 1000;
        p.play();
        t = 1050;
        p.tick();
        QCOMPARE(p.frame(), 1);
        t = 1100;
        p.tick();
        QCOMPARE(p.frame(), 2);
    }

    void playerStopsWithoutLoop()
    {
        AnimationPlayer p;
        fakeClock(p);
        p.setDurations({100, 100, 100});
        p.setLoop(false);
        QSignalSpy playing(&p, &AnimationPlayer::playingChanged);
        p.play();
        t = 1000;
        p.tick();
        QCOMPARE(p.frame(), 2);
        QVERIFY(!p.isPlaying());
        QCOMPARE(playing.count(), 2);
        QCOMPARE(playing.last().at(0).toBool(), false);
    }

    void setFrameWhilePlayingRestarts()
    {
        AnimationPlayer p;
        fakeClock(p);
        p.setDurations({100, 100, 100});
        p.play();
        t = 50;
        p.setFrame(2);
        t = 140;
        p.tick();
        QCOMPARE(p.frame(), 2);
        t = 160;
        p.tick();
        QCOMPARE(p.frame(), 0);
    }

    void durationsChangeKeepsFrame()
    {
        AnimationPlayer p;
        fakeClock(p);
        p.setDurations({100, 100, 100});
        p.setFrame(2);
        QSignalSpy frames(&p, &AnimationPlayer::frameChanged);
        p.setDurations({100, 100});
        QCOMPARE(p.frame(), 1);
        QCOMPARE(frames.count(), 1);
        p.setDurations({100, 300});
        QCOMPARE(p.frame(), 1);
        QCOMPARE(frames.count(), 1);
    }

    void singleFrameNeverChanges()
    {
        AnimationPlayer p;
        fakeClock(p);
        p.setDurations({100});
        QSignalSpy frames(&p, &AnimationPlayer::frameChanged);
        p.play();
        t = 999;
        p.tick();
        QCOMPARE(frames.count(), 0);
        p.setDurations({});
        p.tick();
        QCOMPARE(p.frame(), 0);
    }

    void realTimerAdvances()
    {
        AnimationPlayer p;
        p.setDurations({10, 10, 10});
        QSignalSpy frames(&p, &AnimationPlayer::frameChanged);
        p.play();
        QTRY_VERIFY_WITH_TIMEOUT(frames.count() >= 1, 2000);
        p.pause();
    }

    void hundredFramesCompositeFast()
    {
        auto s = Sprite::create(256, 256);
        for (int l = 1; l < 20; ++l)
            s->addLayer(QStringLiteral("L%1").arg(l));
        for (int f = 1; f < 100; ++f)
            s->addFrame();
        for (int l = 0; l < 20; ++l) {
            s->layer(l).opacityPercent = 80;
            for (int f = 0; f < 100; ++f)
                s->ensureCel(l, f).fill(qRgba(l * 10, f * 2, 100, 200));
        }
        QElapsedTimer timer;
        timer.start();
        for (int f = 0; f < 100; ++f)
            QVERIFY(!compositeFrame(*s, f).isNull());
        QVERIFY2(timer.elapsed() < 3000, qPrintable(QString::number(timer.elapsed())));
    }
};

QTEST_MAIN(TstPlayback)
#include "tst_playback.moc"
