#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>

#include "OutlineDialog.h"

class TstOutlineDialog : public QObject
{
    Q_OBJECT

private slots:
    void defaults()
    {
        const QRgb color = qRgba(10, 20, 30, 255);
        OutlineDialog d(color);
        QCOMPARE(d.windowTitle(), QStringLiteral("Contorno"));
        QVERIFY(d.findChild<QPushButton*>(QStringLiteral("outlineColor")));
        auto* side = d.findChild<QComboBox*>(QStringLiteral("outlineInside"));
        QVERIFY(side);
        QCOMPARE(side->count(), 2);
        QCOMPARE(side->itemText(0), QStringLiteral("Por fora"));
        QCOMPARE(side->itemText(1), QStringLiteral("Por dentro"));
        auto* corners = d.findChild<QCheckBox*>(QStringLiteral("outlineCorners"));
        QVERIFY(corners);
        QCOMPARE(corners->text(), QStringLiteral("Cantos"));
        OutlineOptions expected;
        expected.color = color;
        QCOMPARE(d.options(), expected);
    }

    void resultCarriesChoices()
    {
        OutlineDialog d(qRgba(1, 2, 3, 255));
        d.findChild<QComboBox*>(QStringLiteral("outlineInside"))->setCurrentIndex(1);
        d.findChild<QCheckBox*>(QStringLiteral("outlineCorners"))->setChecked(true);
        const OutlineOptions o = d.options();
        QVERIFY(o.inside);
        QVERIFY(o.corners);
        QCOMPARE(o.color, qRgba(1, 2, 3, 255));
    }
};

QTEST_MAIN(TstOutlineDialog)
#include "tst_outlinedialog.moc"
