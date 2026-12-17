#include <QtTest>

#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>

#include "TagDialog.h"

class TstTagDialog : public QObject
{
    Q_OBJECT

private slots:
    void newTagDefaults()
    {
        FrameTag initial;
        initial.name = QStringLiteral("Tag 1");
        initial.from = 1;
        initial.to = 3;
        TagDialog d(initial, false);
        QCOMPARE(d.windowTitle(), QStringLiteral("Nova tag"));
        auto* name = d.findChild<QLineEdit*>(QStringLiteral("tagName"));
        QVERIFY(name);
        QCOMPARE(name->text(), QStringLiteral("Tag 1"));
        auto* direction = d.findChild<QComboBox*>(QStringLiteral("tagDirection"));
        QVERIFY(direction);
        QCOMPARE(direction->count(), 3);
        QCOMPARE(direction->itemText(0), QStringLiteral("Para frente"));
        QCOMPARE(direction->itemText(1), QStringLiteral("Ao contrário"));
        QCOMPARE(direction->itemText(2), QStringLiteral("Vai e volta"));
        QCOMPARE(direction->currentIndex(), 0);
        QVERIFY(d.findChild<QPushButton*>(QStringLiteral("tagColor")));
        auto* remove = d.findChild<QPushButton*>(QStringLiteral("removeTag"));
        QVERIFY(!remove || remove->isHidden());
        QCOMPARE(d.result().remove, false);
    }

    void editShowsRemove()
    {
        FrameTag initial;
        initial.name = QStringLiteral("walk");
        initial.direction = TagDirection::Reverse;
        TagDialog d(initial, true);
        QCOMPARE(d.windowTitle(), QStringLiteral("Editar tag"));
        QCOMPARE(d.findChild<QComboBox*>(QStringLiteral("tagDirection"))->currentIndex(), 1);
        auto* remove = d.findChild<QPushButton*>(QStringLiteral("removeTag"));
        QVERIFY(remove);
        QVERIFY(!remove->isHidden());
        QCOMPARE(remove->text(), QStringLiteral("Apagar tag"));
        remove->click();
        QCOMPARE(d.QDialog::result(), int(QDialog::Accepted));
        QVERIFY(d.result().remove);
    }

    void resultCarriesFields()
    {
        FrameTag initial;
        initial.name = QStringLiteral("Tag 2");
        initial.from = 2;
        initial.to = 5;
        initial.color = qRgb(1, 2, 3);
        TagDialog d(initial, false);
        d.findChild<QLineEdit*>(QStringLiteral("tagName"))->setText(QStringLiteral("idle"));
        d.findChild<QComboBox*>(QStringLiteral("tagDirection"))->setCurrentIndex(2);
        const TagDialogResult r = d.result();
        QCOMPARE(r.remove, false);
        QCOMPARE(r.tag.name, QStringLiteral("idle"));
        QCOMPARE(r.tag.direction, TagDirection::PingPong);
        QCOMPARE(r.tag.from, 2);
        QCOMPARE(r.tag.to, 5);
        QCOMPARE(r.tag.color, qRgb(1, 2, 3));
    }
};

QTEST_MAIN(TstTagDialog)
#include "tst_tagdialog.moc"
