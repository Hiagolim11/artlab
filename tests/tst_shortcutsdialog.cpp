#include <QtTest>

#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>

#include "ShortcutsDialog.h"

namespace {

QKeySequence key(const char* text)
{
    return QKeySequence(QString::fromLatin1(text));
}

QString native(const QList<QKeySequence>& keys)
{
    return QKeySequence::listToString(keys, QKeySequence::NativeText);
}

QList<ShortcutEntry> sample()
{
    return {
        {QStringLiteral("Arquivo › Novo…"), {key("Ctrl+N")}, {key("Ctrl+N")}},
        {QStringLiteral("Editar › Copiar"), {key("Ctrl+C")}, {key("Ctrl+C")}},
        {QStringLiteral("Ferramentas › Lápis"), {key("B")}, {key("B")}},
        {QStringLiteral("Editar › Refazer"), {key("Ctrl+Y"), key("Ctrl+Shift+Z")}, {key("Ctrl+Y"), key("Ctrl+Shift+Z")}},
    };
}

} // namespace

class TstShortcutsDialog : public QObject
{
    Q_OBJECT
    std::unique_ptr<ShortcutsDialog> d;
    QTableWidget* table = nullptr;
    QKeySequenceEdit* edit = nullptr;

    void press(const char* text)
    {
        edit->setKeySequence(key(text));
        emit edit->editingFinished();
    }
    QPushButton* button(const char* name) { return d->findChild<QPushButton*>(QLatin1String(name)); }

private slots:
    void init()
    {
        d = std::make_unique<ShortcutsDialog>(sample());
        table = d->findChild<QTableWidget*>(QStringLiteral("shortcutTable"));
        edit = d->findChild<QKeySequenceEdit*>(QStringLiteral("shortcutEdit"));
        QVERIFY(table);
        QVERIFY(edit);
        QCOMPARE(d->windowTitle(), QStringLiteral("Atalhos de teclado"));
    }
    void cleanup() { d.reset(); }

    void listsEntries()
    {
        QCOMPARE(table->rowCount(), 4);
        QCOMPARE(table->item(0, 0)->text(), QStringLiteral("Arquivo › Novo…"));
        QCOMPARE(table->item(0, 1)->text(), native({key("Ctrl+N")}));
        QCOMPARE(table->item(3, 1)->text(), native({key("Ctrl+Y"), key("Ctrl+Shift+Z")}));
        table->setCurrentCell(2, 0);
        QCOMPARE(edit->keySequence(), key("B"));
    }

    void assignStealsFromOther()
    {
        table->setCurrentCell(0, 0);
        press("Ctrl+C");
        const auto e = d->entries();
        QCOMPARE(e[0].current, QList<QKeySequence>{key("Ctrl+C")});
        QVERIFY(e[1].current.isEmpty());
        QCOMPARE(d->findChild<QLabel*>(QStringLiteral("shortcutConflict"))->text(),
                 QStringLiteral("Tirado de Editar › Copiar"));
        QCOMPARE(table->item(1, 1)->text(), QString());
        QCOMPARE(table->item(0, 1)->text(), native({key("Ctrl+C")}));
        table->setCurrentCell(2, 0);
        press("P"); // sem conflito: o aviso some
        QCOMPARE(d->findChild<QLabel*>(QStringLiteral("shortcutConflict"))->text(), QString());
    }

    void clearAndDefault()
    {
        table->setCurrentCell(2, 0);
        button("clearShortcut")->click();
        QVERIFY(d->entries()[2].current.isEmpty());
        QVERIFY(edit->keySequence().isEmpty());
        button("defaultShortcut")->click();
        QCOMPARE(d->entries()[2].current, QList<QKeySequence>{key("B")});
        table->setCurrentCell(3, 0);
        press("Ctrl+R");
        QCOMPARE(d->entries()[3].current, QList<QKeySequence>{key("Ctrl+R")});
        button("defaultShortcut")->click();
        QCOMPARE(d->entries()[3].current, (QList<QKeySequence>{key("Ctrl+Y"), key("Ctrl+Shift+Z")}));
    }

    void filterHidesRows()
    {
        auto* filter = d->findChild<QLineEdit*>(QStringLiteral("shortcutFilter"));
        QVERIFY(filter);
        filter->setText(QStringLiteral("copi"));
        QVERIFY(table->isRowHidden(0));
        QVERIFY(!table->isRowHidden(1));
        QVERIFY(table->isRowHidden(2));
        filter->setText(QStringLiteral("ctrl+n"));
        QVERIFY(!table->isRowHidden(0));
        QVERIFY(table->isRowHidden(1));
        filter->clear();
        for (int r = 0; r < table->rowCount(); ++r)
            QVERIFY(!table->isRowHidden(r));
    }

    void resetAll()
    {
        table->setCurrentCell(0, 0);
        press("F5");
        table->setCurrentCell(2, 0);
        button("clearShortcut")->click();
        button("resetAllShortcuts")->click();
        const auto e = d->entries();
        for (const ShortcutEntry& s : e)
            QCOMPARE(s.current, s.defaults);
        QCOMPARE(table->item(0, 1)->text(), native({key("Ctrl+N")}));
    }
};

QTEST_MAIN(TstShortcutsDialog)
#include "tst_shortcutsdialog.moc"
