#include <QtTest>

#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>

#include "PaletteVariantsDialog.h"

class TstPaletteVariantsDialog : public QObject
{
    Q_OBJECT

    const QRgb red = qRgba(255, 0, 0, 255);
    const QRgb green = qRgba(0, 255, 0, 255);
    const QRgb blue = qRgba(0, 0, 255, 255);

    template <typename T>
    static T* child(PaletteVariantsDialog& d, const char* name)
    {
        T* w = d.findChild<T*>(QLatin1String(name));
        if (!w)
            qFatal("falta %s", name);
        return w;
    }
    static QStringList listItems(PaletteVariantsDialog& d)
    {
        auto* list = child<QListWidget>(d, "variantList");
        QStringList items;
        for (int i = 0; i < list->count(); ++i)
            items.append(list->item(i)->text());
        return items;
    }

private slots:
    void listsPaletteRows()
    {
        PaletteVariantsDialog d({PaletteVariant{QStringLiteral("A"), {{green, blue}}}}, {red, green}, 0);
        QCOMPARE(d.windowTitle(), QStringLiteral("Variações de paleta"));
        auto* table = child<QTableWidget>(d, "variantColors");
        QCOMPARE(table->rowCount(), 2);
        QCOMPARE(table->columnCount(), 2);
        QCOMPARE(table->item(0, 0)->background().color().rgba(), red);
        QCOMPARE(table->item(0, 1)->background().color().rgba(), red);
        QCOMPARE(table->item(1, 0)->background().color().rgba(), green);
        QCOMPARE(table->item(1, 1)->background().color().rgba(), blue);
        QVERIFY(child<QLabel>(d, "variantHint")->isHidden());
    }

    void pickingSetsSwap()
    {
        PaletteVariantsDialog d({PaletteVariant{QStringLiteral("A"), {}}}, {red, green}, 0);
        QRgb asked = 0;
        d.askColor = [&](QRgb c) -> std::optional<QRgb> {
            asked = c;
            return blue;
        };
        auto* table = child<QTableWidget>(d, "variantColors");
        emit table->cellClicked(0, 0); // coluna da paleta: não pergunta
        QCOMPARE(asked, 0u);
        emit table->cellClicked(0, 1);
        QCOMPARE(asked, red);
        QVERIFY(d.variants()[0].swaps == (std::vector<ColorSwap>{{red, blue}}));
        QCOMPARE(table->item(0, 1)->background().color().rgba(), blue);
        // escolher de novo troca a mesma cor (não duplica)
        d.askColor = [&](QRgb) -> std::optional<QRgb> { return green; };
        emit table->cellClicked(0, 1);
        QVERIFY(d.variants()[0].swaps == (std::vector<ColorSwap>{{red, green}}));
        // cancelar não muda nada
        d.askColor = [](QRgb) -> std::optional<QRgb> { return std::nullopt; };
        emit table->cellClicked(0, 1);
        QVERIFY(d.variants()[0].swaps == (std::vector<ColorSwap>{{red, green}}));
        table->setCurrentCell(0, 1);
        child<QPushButton>(d, "variantReset")->click();
        QVERIFY(d.variants()[0].swaps.empty());
        QCOMPARE(table->item(0, 1)->background().color().rgba(), red);
    }

    void addDuplicateRemove()
    {
        PaletteVariantsDialog d({PaletteVariant{QStringLiteral("A"), {{red, blue}}}}, {red}, 0);
        child<QPushButton>(d, "variantDuplicate")->click();
        QCOMPARE(listItems(d), (QStringList{QStringLiteral("A"), QStringLiteral("A (cópia)")}));
        QCOMPARE(child<QListWidget>(d, "variantList")->currentRow(), 1);
        QVERIFY(d.variants()[1].swaps == (std::vector<ColorSwap>{{red, blue}}));
        child<QPushButton>(d, "variantAdd")->click();
        QCOMPARE(listItems(d).last(), QStringLiteral("Variação 3"));
        QVERIFY(d.variants()[2].swaps.empty());
        QCOMPARE(child<QLineEdit>(d, "variantName")->text(), QStringLiteral("Variação 3"));
        child<QPushButton>(d, "variantRemove")->click();
        QCOMPARE(d.variants().size(), size_t(2));
        child<QListWidget>(d, "variantList")->setCurrentRow(0);
        child<QPushButton>(d, "variantRemove")->click();
        child<QPushButton>(d, "variantRemove")->click();
        QVERIFY(d.variants().empty());
        QVERIFY(!child<QPushButton>(d, "variantRemove")->isEnabled());
        QVERIFY(!child<QPushButton>(d, "variantDuplicate")->isEnabled());
        QVERIFY(!child<QTableWidget>(d, "variantColors")->isEnabled());
    }

    void nameEditsList()
    {
        PaletteVariantsDialog d({PaletteVariant{QStringLiteral("A"), {}}, PaletteVariant{QStringLiteral("B"), {}}},
                                {red}, 1);
        QCOMPARE(child<QListWidget>(d, "variantList")->currentRow(), 1);
        auto* name = child<QLineEdit>(d, "variantName");
        QCOMPARE(name->text(), QStringLiteral("B"));
        name->setText(QStringLiteral("Gelo"));
        QCOMPARE(listItems(d), (QStringList{QStringLiteral("A"), QStringLiteral("Gelo")}));
        QCOMPARE(d.variants()[1].name, QStringLiteral("Gelo"));
    }

    void emptyPaletteShowsHint()
    {
        PaletteVariantsDialog d({}, {}, 0);
        QCOMPARE(child<QTableWidget>(d, "variantColors")->rowCount(), 0);
        auto* hint = child<QLabel>(d, "variantHint");
        QVERIFY(!hint->isHidden());
        QCOMPARE(hint->text(), QStringLiteral("A paleta está vazia."));
    }
};

QTEST_MAIN(TstPaletteVariantsDialog)
#include "tst_palettevariantsdialog.moc"
