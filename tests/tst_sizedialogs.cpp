#include <QtTest>

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>

#include "CanvasSizeDialog.h"
#include "SpriteSizeDialog.h"

namespace {

template <typename T>
T* child(QWidget* w, const char* name)
{
    return w->findChild<T*>(QLatin1String(name));
}

QToolButton* anchorButton(QWidget* w, int column, int row)
{
    return w->findChild<QToolButton*>(QStringLiteral("anchor-%1-%2").arg(column).arg(row));
}

int checkedAnchors(QWidget* w)
{
    int n = 0;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            n += anchorButton(w, c, r)->isChecked() ? 1 : 0;
    return n;
}

} // namespace

class TstSizeDialogs : public QObject
{
    Q_OBJECT

private slots:
    void canvasDefaults()
    {
        CanvasSizeDialog d(QSize(32, 16));
        QCOMPARE(d.size(), QSize(32, 16));
        QCOMPARE(d.anchor().column, 1);
        QCOMPARE(d.anchor().row, 1);
        QVERIFY(anchorButton(&d, 1, 1)->isChecked());
        QCOMPARE(checkedAnchors(&d), 1);
        QVERIFY(child<QLabel>(&d, "currentSizeLabel")->text().contains(QStringLiteral("32×16")));
        QCOMPARE(d.windowTitle(), QStringLiteral("Tamanho da tela"));
    }

    void canvasAnchorClick()
    {
        CanvasSizeDialog d(QSize(32, 16));
        anchorButton(&d, 2, 0)->click();
        QCOMPARE(d.anchor().column, 2);
        QCOMPARE(d.anchor().row, 0);
        QCOMPARE(checkedAnchors(&d), 1);
        child<QSpinBox>(&d, "widthSpin")->setValue(48);
        QCOMPARE(d.size(), QSize(48, 16));
        QCOMPARE(child<QSpinBox>(&d, "heightSpin")->maximum(), 2048);
    }

    void canvasOkText()
    {
        CanvasSizeDialog d(QSize(8, 8));
        auto* box = d.findChild<QDialogButtonBox*>();
        QVERIFY(box);
        QCOMPARE(box->button(QDialogButtonBox::Ok)->text(), QStringLiteral("Aplicar"));
    }

    void spriteDefaults()
    {
        SpriteSizeDialog d(QSize(32, 16));
        QCOMPARE(d.size(), QSize(32, 16));
        QCOMPARE(child<QSpinBox>(&d, "percentSpin")->value(), 100);
        QVERIFY(child<QCheckBox>(&d, "keepRatio")->isChecked());
        QCOMPARE(d.windowTitle(), QStringLiteral("Redimensionar sprite"));
        auto* box = d.findChild<QDialogButtonBox*>();
        QCOMPARE(box->button(QDialogButtonBox::Ok)->text(), QStringLiteral("Aplicar"));
    }

    void spritePercentScalesBoth()
    {
        SpriteSizeDialog d(QSize(32, 16));
        child<QSpinBox>(&d, "percentSpin")->setValue(200);
        QCOMPARE(d.size(), QSize(64, 32));
        QCOMPARE(child<QSpinBox>(&d, "widthSpin")->value(), 64);
        QCOMPARE(child<QSpinBox>(&d, "heightSpin")->value(), 32);
    }

    void spriteRatioKept()
    {
        SpriteSizeDialog d(QSize(32, 16));
        child<QSpinBox>(&d, "widthSpin")->setValue(48);
        QCOMPARE(child<QSpinBox>(&d, "heightSpin")->value(), 24);
        QCOMPARE(child<QSpinBox>(&d, "percentSpin")->value(), 150);
        child<QSpinBox>(&d, "heightSpin")->setValue(8);
        QCOMPARE(d.size(), QSize(16, 8));
        QCOMPARE(child<QSpinBox>(&d, "percentSpin")->value(), 50);
    }

    void spriteRatioOff()
    {
        SpriteSizeDialog d(QSize(32, 16));
        child<QCheckBox>(&d, "keepRatio")->click();
        child<QSpinBox>(&d, "widthSpin")->setValue(48);
        QCOMPARE(d.size(), QSize(48, 16));
    }

    void spriteClampsToMax()
    {
        SpriteSizeDialog d(QSize(2048, 1024));
        child<QSpinBox>(&d, "percentSpin")->setValue(200);
        QCOMPARE(d.size(), QSize(2048, 1024));
    }
};

QTEST_MAIN(TstSizeDialogs)
#include "tst_sizedialogs.moc"
