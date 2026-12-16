#include <QtTest>

#include <QRadioButton>
#include <QSpinBox>

#include "NewSprite.h"
#include "NewSpriteDialog.h"

class TstNewSpriteDialog : public QObject
{
    Q_OBJECT
private slots:
    void defaults()
    {
        NewSpriteDialog d;
        const NewSpriteOptions o = d.options();
        QCOMPARE(o.width, 32);
        QCOMPARE(o.height, 32);
        QVERIFY(!o.background);
    }

    void presetSetsSquare()
    {
        NewSpriteDialog d;
        d.setPreset(128);
        QCOMPARE(d.options().width, 128);
        QCOMPARE(d.options().height, 128);
    }

    void spinBoxesLimitRange()
    {
        NewSpriteDialog d;
        const auto spins = d.findChildren<QSpinBox*>();
        QCOMPARE(spins.size(), 2);
        for (QSpinBox* s : spins) {
            QCOMPARE(s->minimum(), 1);
            QCOMPARE(s->maximum(), 2048);
        }
    }

    void typedSizeIsUsed()
    {
        NewSpriteDialog d;
        auto* w = d.findChild<QSpinBox*>(QStringLiteral("widthSpin"));
        auto* h = d.findChild<QSpinBox*>(QStringLiteral("heightSpin"));
        QVERIFY(w && h);
        w->setValue(40);
        h->setValue(24);
        QCOMPARE(d.options().width, 40);
        QCOMPARE(d.options().height, 24);
    }

    void colorBackgroundDefaultsToBlack()
    {
        NewSpriteDialog d;
        auto* radio = d.findChild<QRadioButton*>(QStringLiteral("colorBackground"));
        QVERIFY(radio);
        radio->setChecked(true);
        QVERIFY(d.options().background);
        QCOMPARE(*d.options().background, qRgba(0, 0, 0, 255));
    }
};

QTEST_MAIN(TstNewSpriteDialog)
#include "tst_newspritedialog.moc"
