#include <QtTest>

#include <QDialogButtonBox>
#include <QPushButton>
#include <QSpinBox>

#include "RampDialog.h"

class TstRampDialog : public QObject
{
    Q_OBJECT

    template <typename T>
    static T* child(QWidget& w, const char* name)
    {
        T* c = w.findChild<T*>(QLatin1String(name));
        if (!c)
            qFatal("falta o filho %s", name);
        return c;
    }

private slots:
    void defaultsAndRanges()
    {
        RampOptions initial;
        initial.base = qRgb(40, 120, 200);
        RampDialog d(initial);
        QCOMPARE(d.windowTitle(), QStringLiteral("Gerar rampa de cores"));
        QCOMPARE(d.options(), initial);
        auto* count = child<QSpinBox>(d, "rampCount");
        auto* hue = child<QSpinBox>(d, "rampHue");
        auto* sat = child<QSpinBox>(d, "rampSaturation");
        auto* light = child<QSpinBox>(d, "rampLightness");
        QCOMPARE(count->value(), 5);
        QCOMPARE(count->minimum(), 2);
        QCOMPARE(count->maximum(), 16);
        QCOMPARE(hue->value(), 20);
        QCOMPARE(hue->maximum(), 90);
        QCOMPARE(sat->value(), 10);
        QCOMPARE(sat->maximum(), 50);
        QCOMPARE(light->value(), 70);
        QCOMPARE(light->minimum(), 20);
        QCOMPARE(light->maximum(), 95);
        QVERIFY(child<QPushButton>(d, "rampBase"));
        auto* buttons = d.findChild<QDialogButtonBox*>();
        QVERIFY(buttons);
        QCOMPARE(buttons->button(QDialogButtonBox::Ok)->text(), QStringLiteral("Adicionar"));
        QCOMPARE(buttons->button(QDialogButtonBox::Cancel)->text(), QStringLiteral("Cancelar"));
    }

    void previewFollowsOptions()
    {
        RampDialog d(RampOptions{});
        QCOMPARE(d.previewColors(), colorRamp(d.options()));
        child<QSpinBox>(d, "rampCount")->setValue(7);
        child<QSpinBox>(d, "rampHue")->setValue(45);
        QCOMPARE(d.options().count, 7);
        QCOMPARE(d.options().hueShift, 45);
        QCOMPARE(d.previewColors().size(), 7);
        QCOMPARE(d.previewColors(), colorRamp(d.options()));
        QVERIFY(child<QWidget>(d, "rampPreview")->isVisible() || !d.isVisible());
    }
};

QTEST_MAIN(TstRampDialog)
#include "tst_rampdialog.moc"
