#include <QtTest>

#include <QComboBox>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStandardPaths>

#include "NewSprite.h"
#include "NewSpriteDialog.h"

class TstNewSpriteDialog : public QObject
{
    Q_OBJECT
    static int findItem(QComboBox* combo, const QString& prefix)
    {
        for (int i = 0; i < combo->count(); ++i)
            if (combo->itemText(i).startsWith(prefix))
                return i;
        return -1;
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("ArtLab-teste"));
        QCoreApplication::setApplicationName(QStringLiteral("ArtLab-teste"));
        QStandardPaths::setTestModeEnabled(true);
    }

    void init() { QSettings().remove(QStringLiteral("newSprite")); }

    void presetsCoverGroups()
    {
        QStringList groups;
        QStringList labels;
        for (const SizePreset& p : spriteSizePresets()) {
            if (!groups.contains(p.group))
                groups << p.group;
            labels << p.label;
        }
        QCOMPARE(groups, (QStringList{QStringLiteral("Personagens e objetos"), QStringLiteral("Tiles"),
                                      QStringLiteral("Telas de jogo")}));
        for (const char* l : {"8×8", "16×32", "32×64", "160×144 (Game Boy)", "640×360"})
            QVERIFY2(labels.contains(QString::fromUtf8(l)), l);
        QCOMPARE(tileSizeChoices(), (QList<int>{8, 16, 24, 32, 48, 64}));
    }

    void comboHasHeadersAndCustom()
    {
        NewSpriteDialog d;
        auto* combo = d.findChild<QComboBox*>(QStringLiteral("sizeCombo"));
        QVERIFY(combo);
        QCOMPARE(combo->itemText(combo->count() - 1), QStringLiteral("Personalizado"));
        const int header = findItem(combo, QStringLiteral("Telas de jogo"));
        QVERIFY(header >= 0);
        auto* model = qobject_cast<QStandardItemModel*>(combo->model());
        QVERIFY(model);
        QVERIFY(!(model->item(header)->flags() & Qt::ItemIsEnabled));
        QCOMPARE(combo->currentText(), QStringLiteral("32×32")); // padrão
    }

    void comboFillsSize()
    {
        NewSpriteDialog d;
        auto* combo = d.findChild<QComboBox*>(QStringLiteral("sizeCombo"));
        QVERIFY(combo);
        combo->setCurrentIndex(findItem(combo, QStringLiteral("160×144")));
        QCOMPARE(d.options().width, 160);
        QCOMPARE(d.options().height, 144);
    }

    void editingSpinSelectsCustom()
    {
        NewSpriteDialog d;
        auto* combo = d.findChild<QComboBox*>(QStringLiteral("sizeCombo"));
        auto* w = d.findChild<QSpinBox*>(QStringLiteral("widthSpin"));
        QVERIFY(combo && w);
        w->setValue(33);
        QCOMPARE(combo->currentText(), QStringLiteral("Personalizado"));
        w->setValue(16);
        d.findChild<QSpinBox*>(QStringLiteral("heightSpin"))->setValue(32);
        QCOMPARE(combo->currentText(), QStringLiteral("16×32")); // voltou a um tamanho da lista
    }

    void remembersLastSize()
    {
        {
            NewSpriteDialog d;
            d.findChild<QSpinBox*>(QStringLiteral("widthSpin"))->setValue(48);
            d.findChild<QSpinBox*>(QStringLiteral("heightSpin"))->setValue(30);
            d.accept();
        }
        NewSpriteDialog again;
        QCOMPARE(again.options().width, 48);
        QCOMPARE(again.options().height, 30);
        QCOMPARE(again.findChild<QComboBox*>(QStringLiteral("sizeCombo"))->currentText(),
                 QStringLiteral("Personalizado"));
    }

    void canceledSizeIsForgotten()
    {
        {
            NewSpriteDialog d;
            d.findChild<QSpinBox*>(QStringLiteral("widthSpin"))->setValue(100);
            d.reject();
        }
        QCOMPARE(NewSpriteDialog().options().width, 32);
    }

    void badRememberedSizeIsClamped()
    {
        QSettings().setValue(QStringLiteral("newSprite/width"), 99999);
        QSettings().setValue(QStringLiteral("newSprite/height"), -3);
        NewSpriteDialog d;
        QCOMPARE(d.options().width, 2048);
        QCOMPARE(d.options().height, 1);
    }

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
