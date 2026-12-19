#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>

#include "SpriteSlicesDialog.h"

class TstSpriteSlicesDialog : public QObject
{
    Q_OBJECT

    static SpriteSlice slice(const QString& name, QRect bounds)
    {
        SpriteSlice s;
        s.name = name;
        s.bounds = bounds;
        return s;
    }
    template <typename T>
    static T* child(SpriteSlicesDialog& d, const char* name)
    {
        T* w = d.findChild<T*>(QLatin1String(name));
        if (!w)
            qFatal("falta %s", name);
        return w;
    }

private slots:
    void opensOnCurrent()
    {
        SpriteSlicesDialog d({slice("a", {0, 0, 2, 2}), slice("b", {1, 1, 3, 3})}, QSize(8, 8), 1);
        QCOMPARE(d.windowTitle(), QStringLiteral("Slices"));
        auto* list = child<QListWidget>(d, "sliceList");
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->currentRow(), 1);
        QCOMPARE(child<QLineEdit>(d, "sliceName")->text(), QStringLiteral("b"));
        QCOMPARE(child<QSpinBox>(d, "sliceW")->value(), 3);
    }

    void editsSelectedSlice()
    {
        SpriteSlicesDialog d({slice("a", {0, 0, 2, 2})}, QSize(8, 8), 0);
        auto* name = child<QLineEdit>(d, "sliceName");
        name->setText(QStringLiteral("botao"));
        QCOMPARE(child<QListWidget>(d, "sliceList")->item(0)->text(), QStringLiteral("botao"));
        child<QSpinBox>(d, "sliceX")->setValue(3);
        child<QSpinBox>(d, "sliceW")->setValue(4);
        const auto out = d.slices();
        QCOMPARE(out.size(), size_t(1));
        QCOMPARE(out[0].name, QStringLiteral("botao"));
        QCOMPARE(out[0].bounds, QRect(3, 0, 4, 2));
    }

    void nineSliceDefaults()
    {
        SpriteSlicesDialog d({slice("a", {0, 0, 7, 6})}, QSize(8, 8), 0);
        auto* nine = child<QCheckBox>(d, "sliceNine");
        QVERIFY(!nine->isChecked());
        QVERIFY(!d.slices()[0].center);
        nine->setChecked(true);
        QVERIFY(d.slices()[0].center);
        QCOMPARE(*d.slices()[0].center, QRect(2, 2, 3, 2)); // terços: 7/3 = 2 → 7 − 4 = 3; 6/3 = 2 → 2
        nine->setChecked(false);
        QVERIFY(!d.slices()[0].center);
    }

    void pivotPresets()
    {
        SpriteSlicesDialog d({slice("a", {1, 1, 6, 4})}, QSize(8, 8), 0);
        auto* pivot = child<QCheckBox>(d, "slicePivot");
        pivot->setChecked(true);
        QCOMPARE(*d.slices()[0].pivot, QPoint(3, 4)); // ligar = base ao centro
        auto* preset = child<QComboBox>(d, "pivotPreset");
        QCOMPARE(preset->count(), 4);
        QCOMPARE(preset->itemText(1), QStringLiteral("Centro"));
        QCOMPARE(preset->itemText(2), QStringLiteral("Base ao centro"));
        QCOMPARE(preset->itemText(3), QStringLiteral("Canto superior esquerdo"));
        preset->setCurrentIndex(1);
        QCOMPARE(*d.slices()[0].pivot, QPoint(3, 2));
        QCOMPARE(preset->currentIndex(), 0); // volta para "Posição rápida…"
        preset->setCurrentIndex(3);
        QCOMPARE(*d.slices()[0].pivot, QPoint(0, 0));
        pivot->setChecked(false);
        QVERIFY(!d.slices()[0].pivot);
    }

    void addAndRemove()
    {
        SpriteSlicesDialog d({slice("a", {0, 0, 2, 2})}, QSize(8, 6), 0);
        child<QPushButton>(d, "sliceAdd")->click();
        auto* list = child<QListWidget>(d, "sliceList");
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->currentRow(), 1);
        auto out = d.slices();
        QCOMPARE(out[1].name, QStringLiteral("Slice 2"));
        QCOMPARE(out[1].bounds, QRect(0, 0, 8, 6));
        QCOMPARE(out[1].color, defaultSliceColor(1));
        auto* remove = child<QPushButton>(d, "sliceRemove");
        remove->click();
        remove->click();
        QCOMPARE(list->count(), 0);
        QVERIFY(d.slices().empty());
        QVERIFY(!child<QLineEdit>(d, "sliceName")->isEnabled());
        QVERIFY(!remove->isEnabled());
    }

    void centerTooBigIsClamped()
    {
        SpriteSlicesDialog d({slice("a", {0, 0, 4, 4})}, QSize(8, 8), 0);
        child<QCheckBox>(d, "sliceNine")->setChecked(true);
        child<QSpinBox>(d, "centerX")->setValue(1);
        child<QSpinBox>(d, "centerY")->setValue(1);
        child<QSpinBox>(d, "centerW")->setValue(10);
        child<QSpinBox>(d, "centerH")->setValue(10);
        QCOMPARE(*d.slices()[0].center, QRect(1, 1, 3, 3));
    }
};

QTEST_MAIN(TstSpriteSlicesDialog)
#include "tst_spriteslicesdialog.moc"
