#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QStandardItemModel>

#include "ToolOptionsPanel.h"

class TstToolOptionsPanel : public QObject
{
    Q_OBJECT
    template <typename T>
    T* child(ToolOptionsPanel& p, const char* name)
    {
        T* w = p.findChild<T*>(QLatin1String(name));
        if (!w)
            qFatal("falta o filho %s", name);
        return w;
    }

private slots:
    void defaults()
    {
        ToolOptionsPanel p;
        const ToolOptions o = p.options();
        QCOMPARE(o.brush.size, 1);
        QCOMPARE(o.brush.shape, BrushShape::Square);
        QVERIFY(!o.brush.pixelPerfect);
        QVERIFY(!o.shapeFilled);
        QVERIFY(o.fillContiguous);
        QCOMPARE(o.fillTolerance, 0);
        QVERIFY(!o.symmetry.horizontal);
        QVERIFY(!o.symmetry.vertical);
        QCOMPARE(child<QSpinBox>(p, "sizeSpin")->maximum(), 32);
        QCOMPARE(child<QSpinBox>(p, "toleranceSpin")->maximum(), 100);
        QCOMPARE(child<QComboBox>(p, "tipCombo")->itemText(1), QStringLiteral("Redonda"));
    }

    void customTipNeedsImage()
    {
        ToolOptionsPanel p;
        auto* tip = child<QComboBox>(p, "tipCombo");
        QCOMPARE(tip->count(), 3);
        QCOMPARE(tip->itemText(2), QStringLiteral("Personalizada"));
        auto* model = qobject_cast<QStandardItemModel*>(tip->model());
        QVERIFY(model);
        QVERIFY(!model->item(2)->isEnabled());
        auto* colorCheck = child<QCheckBox>(p, "brushColorCheck");
        QCOMPARE(colorCheck->text(), QStringLiteral("Pintar com a cor principal"));
        QVERIFY(!colorCheck->isEnabled());

        QImage img(3, 3, QImage::Format_ARGB32);
        img.fill(qRgba(200, 30, 30, 255));
        ToolOptions o;
        o.brush.shape = BrushShape::Custom;
        o.brush.image = img;
        p.setOptions(o);
        QVERIFY(model->item(2)->isEnabled());
        QCOMPARE(tip->currentIndex(), 2);
        QVERIFY(!child<QSpinBox>(p, "sizeSpin")->isEnabled());
        QVERIFY(!child<QCheckBox>(p, "pixelPerfectCheck")->isEnabled());
        QVERIFY(colorCheck->isEnabled());
        QCOMPARE(p.options().brush.shape, BrushShape::Custom);
        QCOMPARE(p.options().brush.image, img);

        QSignalSpy spy(&p, &ToolOptionsPanel::optionsChanged);
        colorCheck->setChecked(true);
        QCOMPARE(spy.count(), 1);
        QVERIFY(p.options().brush.imageUsesColor);

        tip->setCurrentIndex(0);
        QCOMPARE(p.options().brush.shape, BrushShape::Square);
        QCOMPARE(p.options().brush.image, img); // continua guardado para voltar
        QVERIFY(child<QSpinBox>(p, "sizeSpin")->isEnabled());
        QVERIFY(!colorCheck->isEnabled());
        QVERIFY(model->item(2)->isEnabled());
    }

    void controlsEmitOptions()
    {
        ToolOptionsPanel p;
        QSignalSpy spy(&p, &ToolOptionsPanel::optionsChanged);
        child<QSpinBox>(p, "sizeSpin")->setValue(5);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).value<ToolOptions>().brush.size, 5);
        child<QComboBox>(p, "tipCombo")->setCurrentIndex(1);
        QCOMPARE(spy.last().at(0).value<ToolOptions>().brush.shape, BrushShape::Round);
        child<QSpinBox>(p, "toleranceSpin")->setValue(30);
        QCOMPARE(spy.last().at(0).value<ToolOptions>().fillTolerance, 30);
        child<QCheckBox>(p, "filledCheck")->setChecked(true);
        QVERIFY(p.options().shapeFilled);
        child<QCheckBox>(p, "contiguousCheck")->setChecked(false);
        QVERIFY(!p.options().fillContiguous);
        child<QCheckBox>(p, "symmetryHCheck")->setChecked(true);
        QVERIFY(p.options().symmetry.horizontal);
        child<QCheckBox>(p, "symmetryVCheck")->setChecked(true);
        QVERIFY(p.options().symmetry.vertical);
        child<QCheckBox>(p, "pixelPerfectCheck")->setChecked(true);
        QVERIFY(p.options().brush.pixelPerfect);
        QCOMPARE(spy.count(), 8);
    }

    void axisMapsToHalfPixels()
    {
        ToolOptionsPanel p;
        p.setSpriteSize(QSize(16, 12));
        auto* ax = child<QDoubleSpinBox>(p, "axisXSpin");
        auto* ay = child<QDoubleSpinBox>(p, "axisYSpin");
        QCOMPARE(ax->value(), 8.0);
        QCOMPARE(ay->value(), 6.0);
        QCOMPARE(ax->maximum(), 16.0);
        QCOMPARE(ay->maximum(), 12.0);
        QCOMPARE(ax->singleStep(), 0.5);
        ax->setValue(7.5);
        QCOMPARE(p.options().symmetry.axisX2, 15);
        QCOMPARE(p.options().symmetry.axisY2, 12);
    }

    void setOptionsDoesNotEmit()
    {
        ToolOptionsPanel p;
        p.setSpriteSize(QSize(16, 16));
        QSignalSpy spy(&p, &ToolOptionsPanel::optionsChanged);
        ToolOptions o;
        o.brush.size = 7;
        o.brush.shape = BrushShape::Round;
        o.fillTolerance = 55;
        o.symmetry.horizontal = true;
        o.symmetry.axisX2 = 9;
        o.symmetry.axisY2 = 10;
        p.setOptions(o);
        QCOMPARE(spy.count(), 0);
        QCOMPARE(child<QSpinBox>(p, "sizeSpin")->value(), 7);
        QCOMPARE(child<QComboBox>(p, "tipCombo")->currentIndex(), 1);
        QCOMPARE(child<QSpinBox>(p, "toleranceSpin")->value(), 55);
        QVERIFY(child<QCheckBox>(p, "symmetryHCheck")->isChecked());
        QCOMPARE(child<QDoubleSpinBox>(p, "axisXSpin")->value(), 4.5);
        QVERIFY(p.options() == o);
        o.symmetry.axisY2 = -1; // -1 = centro
        p.setOptions(o);
        QCOMPARE(p.options().symmetry.axisY2, 16);
        QCOMPARE(spy.count(), 0);
    }

    void pixelPerfectOnlyForSizeOne()
    {
        ToolOptionsPanel p;
        auto* check = child<QCheckBox>(p, "pixelPerfectCheck");
        QVERIFY(check->isEnabled());
        child<QSpinBox>(p, "sizeSpin")->setValue(2);
        QVERIFY(!check->isEnabled());
    }

    void gradientCombos()
    {
        ToolOptionsPanel p;
        QCOMPARE(p.options().gradientShape, GradientShape::Linear);
        QCOMPARE(p.options().gradientDither, GradientDither::Bayer4);
        auto* shape = child<QComboBox>(p, "gradientShapeCombo");
        auto* dither = child<QComboBox>(p, "gradientDitherCombo");
        QCOMPARE(shape->count(), 2);
        QCOMPARE(shape->itemText(0), QStringLiteral("Linear"));
        QCOMPARE(shape->itemText(1), QStringLiteral("Radial"));
        QStringList items;
        for (int i = 0; i < dither->count(); ++i)
            items << dither->itemText(i);
        QCOMPARE(items, (QStringList{"Suave", "2×2", "4×4", "8×8"}));
        QCOMPARE(dither->currentText(), QStringLiteral("4×4"));
        QSignalSpy spy(&p, &ToolOptionsPanel::optionsChanged);
        shape->setCurrentIndex(1);
        dither->setCurrentIndex(0);
        QCOMPARE(spy.count(), 2);
        QCOMPARE(p.options().gradientShape, GradientShape::Radial);
        QCOMPARE(p.options().gradientDither, GradientDither::Smooth);
        ToolOptions o = p.options();
        o.gradientDither = GradientDither::Bayer8;
        p.setOptions(o);
        QCOMPARE(dither->currentText(), QStringLiteral("8×8"));
    }

    void inkComboRoundTrip()
    {
        ToolOptionsPanel p;
        QCOMPARE(p.options().ink, Ink::Normal);
        auto* combo = child<QComboBox>(p, "inkCombo");
        QCOMPARE(combo->count(), 3);
        QCOMPARE(combo->itemText(0), QStringLiteral("Normal"));
        QCOMPARE(combo->itemText(1), QStringLiteral("Sombrear"));
        QCOMPARE(combo->itemText(2), QStringLiteral("Pontilhado"));
        QSignalSpy spy(&p, &ToolOptionsPanel::optionsChanged);
        combo->setCurrentIndex(1);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).value<ToolOptions>().ink, Ink::Shade);
        ToolOptions o = p.options();
        o.ink = Ink::Dither;
        p.setOptions(o);
        QCOMPARE(combo->currentIndex(), 2);
        QCOMPARE(p.options().ink, Ink::Dither);
    }
};

QTEST_MAIN(TstToolOptionsPanel)
#include "tst_tooloptionspanel.moc"
