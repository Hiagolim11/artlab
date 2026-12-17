#include <QtTest>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QSpinBox>

#include "ReplaceColorDialog.h"

class TstReplaceColorDialog : public QObject
{
    Q_OBJECT

private slots:
    void defaults()
    {
        const QRgb from = qRgba(10, 20, 30, 255);
        const QRgb to = qRgba(40, 50, 60, 255);
        ReplaceColorDialog d(from, to);
        QCOMPARE(d.windowTitle(), QStringLiteral("Trocar cor"));
        QVERIFY(d.findChild<QPushButton*>(QStringLiteral("replaceFrom")));
        QVERIFY(d.findChild<QPushButton*>(QStringLiteral("replaceTo")));
        auto* tolerance = d.findChild<QSpinBox*>(QStringLiteral("replaceTolerance"));
        QVERIFY(tolerance);
        QCOMPARE(tolerance->minimum(), 0);
        QCOMPARE(tolerance->maximum(), 100);
        QCOMPARE(tolerance->suffix(), QStringLiteral("%"));
        auto* scope = d.findChild<QComboBox*>(QStringLiteral("replaceScope"));
        QVERIFY(scope);
        QCOMPARE(scope->count(), 3);
        QCOMPARE(scope->itemText(0), QStringLiteral("Nesta cel"));
        QCOMPARE(scope->itemText(1), QStringLiteral("Em todos os quadros da camada"));
        QCOMPARE(scope->itemText(2), QStringLiteral("Em todo o sprite"));
        auto* box = d.findChild<QDialogButtonBox*>();
        QVERIFY(box);
        QCOMPARE(box->button(QDialogButtonBox::Ok)->text(), QStringLiteral("Aplicar"));
        ColorReplaceOptions expected;
        expected.from = from;
        expected.to = to;
        QCOMPARE(d.options(), expected);
    }

    void resultCarriesChoices()
    {
        ReplaceColorDialog d(qRgba(1, 2, 3, 255), qRgba(4, 5, 6, 255));
        d.findChild<QSpinBox*>(QStringLiteral("replaceTolerance"))->setValue(12);
        d.findChild<QComboBox*>(QStringLiteral("replaceScope"))->setCurrentIndex(2);
        const ColorReplaceOptions o = d.options();
        QCOMPARE(o.tolerance, 12);
        QCOMPARE(o.scope, ReplaceScope::Sprite);
        QCOMPARE(o.from, qRgba(1, 2, 3, 255));
        QCOMPARE(o.to, qRgba(4, 5, 6, 255));
    }
};

QTEST_MAIN(TstReplaceColorDialog)
#include "tst_replacecolordialog.moc"
