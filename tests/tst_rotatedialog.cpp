#include <QtTest>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>

#include "RotateDialog.h"

class TstRotateDialog : public QObject
{
    Q_OBJECT

    static QImage content()
    {
        QImage img(12, 6, QImage::Format_ARGB32);
        img.fill(0);
        for (int x = 0; x < 12; ++x)
            img.setPixel(x, x / 2, qRgba(200, 40, 40, 255));
        return img;
    }

private slots:
    void defaultsAndRanges()
    {
        RotateDialog d(content(), RotateOptions{});
        QCOMPARE(d.windowTitle(), QStringLiteral("Girar"));
        auto* angle = d.findChild<QSpinBox*>(QStringLiteral("rotateAngle"));
        QVERIFY(angle);
        QCOMPARE(angle->value(), 15);
        QCOMPARE(angle->minimum(), -180);
        QCOMPARE(angle->maximum(), 180);
        QCOMPARE(angle->suffix(), QStringLiteral("°"));
        auto* method = d.findChild<QComboBox*>(QStringLiteral("rotateMethod"));
        QVERIFY(method);
        QCOMPARE(method->count(), 2);
        QCOMPARE(method->itemText(0), QStringLiteral("RotSprite (suave)"));
        QCOMPARE(method->itemText(1), QStringLiteral("Pixel a pixel"));
        QCOMPARE(method->currentIndex(), 0);
        QVERIFY(d.findChild<QWidget*>(QStringLiteral("rotatePreview")));
        auto* buttons = d.findChild<QDialogButtonBox*>();
        QCOMPARE(buttons->button(QDialogButtonBox::Ok)->text(), QStringLiteral("Girar"));
        QCOMPARE(buttons->button(QDialogButtonBox::Cancel)->text(), QStringLiteral("Cancelar"));
        QCOMPARE(d.options(), RotateOptions{});

        RotateOptions o;
        o.degrees = -40;
        o.method = RotateMethod::Nearest;
        RotateDialog e(content(), o);
        QCOMPARE(e.options(), o);
    }

    void sliderFollowsSpin()
    {
        RotateDialog d(content(), RotateOptions{});
        auto* angle = d.findChild<QSpinBox*>(QStringLiteral("rotateAngle"));
        auto* slider = d.findChild<QSlider*>(QStringLiteral("rotateSlider"));
        QVERIFY(slider);
        QCOMPARE(slider->minimum(), -180);
        QCOMPARE(slider->maximum(), 180);
        QCOMPARE(slider->value(), 15);
        angle->setValue(72);
        QCOMPARE(slider->value(), 72);
        slider->setValue(-33);
        QCOMPARE(angle->value(), -33);
        QCOMPARE(d.options().degrees, -33);
    }

    void previewMatchesCore()
    {
        RotateDialog d(content(), RotateOptions{});
        QCOMPARE(d.previewImage(), rotatedImage(content(), 15, RotateMethod::RotSprite));
        d.findChild<QSpinBox*>(QStringLiteral("rotateAngle"))->setValue(30);
        d.findChild<QComboBox*>(QStringLiteral("rotateMethod"))->setCurrentIndex(1);
        QCOMPARE(d.options().method, RotateMethod::Nearest);
        QCOMPARE(d.previewImage(), rotatedImage(content(), 30, RotateMethod::Nearest));
    }
};

QTEST_MAIN(TstRotateDialog)
#include "tst_rotatedialog.moc"
