#include <QtTest>

#include <QFile>
#include <QListWidget>
#include <QPlainTextEdit>

#include "LicensesDialog.h"

class TstLicensesDialog : public QObject
{
    Q_OBJECT
private slots:
    void listsSevenLicenses()
    {
        LicensesDialog d;
        auto* list = d.findChild<QListWidget*>(QStringLiteral("license-list"));
        QVERIFY(list);
        QCOMPARE(list->count(), 7);
        for (int i = 0; i < list->count(); ++i) {
            const QString resource = list->item(i)->data(Qt::UserRole).toString();
            QVERIFY2(resource.startsWith(QStringLiteral(":/licenses/")), qPrintable(resource));
            QVERIFY2(QFile::exists(resource), qPrintable(resource));
        }
        // Abre mostrando a primeira (o resumo dos terceiros).
        auto* text = d.findChild<QPlainTextEdit*>(QStringLiteral("license-text"));
        QVERIFY(text && text->isReadOnly());
        QCOMPARE(list->currentRow(), 0);
        QVERIFY(!text->toPlainText().isEmpty());
    }

    void selectingShowsText()
    {
        LicensesDialog d;
        auto* list = d.findChild<QListWidget*>(QStringLiteral("license-list"));
        auto* text = d.findChild<QPlainTextEdit*>(QStringLiteral("license-text"));
        const QList<QListWidgetItem*> lgpl = list->findItems(QStringLiteral("LGPL"), Qt::MatchContains);
        QCOMPARE(lgpl.size(), 1);
        list->setCurrentItem(lgpl.first());
        QVERIFY(text->toPlainText().contains(QStringLiteral("GNU LESSER GENERAL PUBLIC LICENSE")));
        const QList<QListWidgetItem*> miniz = list->findItems(QStringLiteral("miniz"), Qt::MatchContains);
        QCOMPARE(miniz.size(), 1);
        list->setCurrentItem(miniz.first());
        QVERIFY(text->toPlainText().contains(QStringLiteral("MIT"), Qt::CaseInsensitive)
                || text->toPlainText().contains(QStringLiteral("Permission is hereby granted")));
    }
};

QTEST_MAIN(TstLicensesDialog)
#include "tst_licensesdialog.moc"
