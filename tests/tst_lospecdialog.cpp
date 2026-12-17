#include <QtTest>

#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>

#include "LospecDialog.h"

class TstLospecDialog : public QObject
{
    Q_OBJECT

private slots:
    void importEnabledOnlyForValidName()
    {
        LospecDialog d;
        QCOMPARE(d.windowTitle(), QStringLiteral("Importar paleta do Lospec"));
        auto* field = d.findChild<QLineEdit*>(QStringLiteral("lospecSlug"));
        QVERIFY(field);
        auto* ok = d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
        QCOMPARE(ok->text(), QStringLiteral("Importar"));
        QVERIFY(!ok->isEnabled());
        field->setText(QStringLiteral("a b"));
        QVERIFY(!ok->isEnabled());
        field->setText(QStringLiteral("https://lospec.com/palette-list/Sweetie-16"));
        QVERIFY(ok->isEnabled());
        QCOMPARE(d.slug(), QStringLiteral("sweetie-16"));
    }
};

QTEST_MAIN(TstLospecDialog)
#include "tst_lospecdialog.moc"
