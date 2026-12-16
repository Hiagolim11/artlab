#include <QtTest>

#include <QApplication>
#include <QLineEdit>
#include <QScrollArea>

#include "DialogPresentation.h"
#include "ExportDialog.h"
#include "NewSprite.h"
#include "Sprite.h"
#include "TouchColorDialog.h"
#include "UiMode.h"

class TstDialogPresentation : public QObject
{
    Q_OBJECT
private slots:
    void cleanup() { setTouchUi(false); }

    void styleRules()
    {
        QCOMPARE(dialogStyleFor(QSize(360, 740), true), DialogStyle::FullScreen);
        QCOMPARE(dialogStyleFor(QSize(740, 360), true), DialogStyle::FullScreen);
        QCOMPARE(dialogStyleFor(QSize(1280, 800), true), DialogStyle::Window);
        QCOMPARE(dialogStyleFor(QSize(900, 600), true), DialogStyle::Window);
        QCOMPARE(dialogStyleFor(QSize(360, 740), false), DialogStyle::Window);
    }

    void touchBodyScrolls()
    {
        std::unique_ptr<Sprite> sprite = createSprite(NewSpriteOptions{});
        {
            setTouchUi(true);
            ExportDialog d(*sprite, ExportRequest{});
            auto* body = d.findChild<QScrollArea*>(QStringLiteral("dialog-body"));
            QVERIFY(body);
            QVERIFY(body->widget());
            // Os botões ficam fora da área rolável.
            auto* buttons = d.findChild<QWidget*>(QStringLiteral("buttons"));
            QVERIFY(buttons && !body->isAncestorOf(buttons));
        }
        {
            setTouchUi(false);
            ExportDialog d(*sprite, ExportRequest{});
            QVERIFY(!d.findChild<QScrollArea*>(QStringLiteral("dialog-body")));
        }
    }

    void backRejectsDialog()
    {
        QDialog d;
        QTimer::singleShot(50, &d, [&d] { QTest::keyClick(&d, Qt::Key_Back); });
        QTimer::singleShot(3000, &d, [&d] { d.accept(); }); // se Voltar não fechar, o teste falha em vez de travar
        QCOMPARE(execDialog(d), int(QDialog::Rejected));
    }

    void backFromChildRejectsDialog()
    {
        QDialog d;
        auto* field = new QLineEdit(&d);
        QTimer::singleShot(50, &d, [field] { QTest::keyClick(field, Qt::Key_Back); });
        QTimer::singleShot(3000, &d, [&d] { d.accept(); });
        QCOMPARE(execDialog(d), int(QDialog::Rejected));
    }

    void pickColorUsesTouchDialogInTouchMode()
    {
        setTouchUi(true);
        bool sawTouchDialog = false;
        QTimer::singleShot(50, qApp, [&sawTouchDialog] {
            QWidget* modal = QApplication::activeModalWidget();
            sawTouchDialog = qobject_cast<TouchColorDialog*>(modal) != nullptr;
            if (auto* dialog = qobject_cast<QDialog*>(modal))
                dialog->reject();
        });
        QCOMPARE(pickColor(qRgba(1, 2, 3, 255), nullptr, QStringLiteral("Cor")), std::optional<QRgb>());
        QVERIFY(sawTouchDialog);
    }

    void pickColorReturnsChosenColor()
    {
        setTouchUi(true);
        QTimer::singleShot(50, qApp, [] {
            if (auto* dialog = qobject_cast<TouchColorDialog*>(QApplication::activeModalWidget())) {
                dialog->setColor(qRgba(9, 8, 7, 255));
                dialog->accept();
            }
        });
        QCOMPARE(pickColor(qRgba(1, 2, 3, 255), nullptr, QStringLiteral("Cor")), std::optional<QRgb>(qRgba(9, 8, 7, 255)));
    }
};

QTEST_MAIN(TstDialogPresentation)
#include "tst_dialogpresentation.moc"
