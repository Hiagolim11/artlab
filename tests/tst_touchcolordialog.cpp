#include <QtTest>

#include <QAbstractButton>
#include <QColor>
#include <QLineEdit>

#include "TouchColorDialog.h"

namespace {
QWidget* part(TouchColorDialog& d, const char* name)
{
    auto* w = d.findChild<QWidget*>(QLatin1String(name));
    if (!w)
        qWarning("sem a parte %s", name);
    return w;
}

// Arrasta de from até to dentro de w (pressiona, move e solta).
void drag(QWidget* w, QPoint from, QPoint to)
{
    QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, from);
    QTest::mouseMove(w, (from + to) / 2);
    QTest::mouseMove(w, to);
    QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, to);
}
} // namespace

class TstTouchColorDialog : public QObject
{
    Q_OBJECT
private slots:
    void startsWithInitialColor()
    {
        TouchColorDialog d(qRgba(10, 20, 30, 200), QStringLiteral("Cor"), nullptr);
        QCOMPARE(d.color(), qRgba(10, 20, 30, 200));
        QCOMPARE(d.windowTitle(), QStringLiteral("Cor"));
        for (const char* name : {"sv-square", "hue-bar", "alpha-bar", "hex-field", "old-color", "new-color"})
            QVERIFY2(part(d, name), name);
        QCOMPARE(d.findChild<QLineEdit*>(QStringLiteral("hex-field"))->text(), QStringLiteral("#0a141ec8"));
    }

    void dragOnSquareChangesSaturationValue()
    {
        TouchColorDialog d(qRgba(160, 100, 80, 255), QStringLiteral("Cor"), nullptr);
        d.resize(400, 600);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        const int hue = QColor::fromRgba(d.color()).hsvHue();
        QWidget* square = part(d, "sv-square");
        drag(square, square->rect().center(), QPoint(square->width() - 1, 0));
        const QColor c = QColor::fromRgba(d.color());
        QCOMPARE(c.hsvSaturation(), 255);
        QCOMPARE(c.value(), 255);
        QVERIFY(qAbs(c.hsvHue() - hue) <= 1);
        QCOMPARE(c.alpha(), 255);
        // Canto de baixo à esquerda: sem brilho (preto).
        drag(square, square->rect().center(), QPoint(0, square->height() - 1));
        QCOMPARE(QColor::fromRgba(d.color()).value(), 0);
    }

    void hueBarChangesHue()
    {
        TouchColorDialog d(qRgba(255, 0, 0, 255), QStringLiteral("Cor"), nullptr);
        d.resize(400, 600);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QWidget* bar = part(d, "hue-bar");
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, QPoint(bar->width() / 3, bar->height() / 2));
        const QColor c = QColor::fromRgba(d.color());
        QVERIFY2(qAbs(c.hsvHue() - 120) <= 3, qPrintable(QString::number(c.hsvHue()))); // verde
        QCOMPARE(c.hsvSaturation(), 255);
        QCOMPARE(c.value(), 255);
    }

    void alphaBarChangesAlpha()
    {
        TouchColorDialog d(qRgba(0, 0, 255, 255), QStringLiteral("Cor"), nullptr);
        d.resize(400, 600);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QWidget* bar = part(d, "alpha-bar");
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, QPoint(0, bar->height() / 2));
        QCOMPARE(qAlpha(d.color()), 0);
        QCOMPARE(qBlue(d.color()), 255);
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, QPoint(bar->width() - 1, bar->height() / 2));
        QCOMPARE(qAlpha(d.color()), 255);
    }

    void hexFieldAcceptsRgbAndRgba()
    {
        TouchColorDialog d(qRgba(0, 0, 0, 255), QStringLiteral("Cor"), nullptr);
        auto* hex = d.findChild<QLineEdit*>(QStringLiteral("hex-field"));
        QVERIFY(hex);
        hex->setText(QStringLiteral("#ff000080"));
        emit hex->editingFinished();
        QCOMPARE(d.color(), qRgba(255, 0, 0, 128));
        hex->setText(QStringLiteral("#00FF00"));
        emit hex->editingFinished();
        QCOMPARE(d.color(), qRgba(0, 255, 0, 255));
        hex->setText(QStringLiteral("lixo"));
        emit hex->editingFinished();
        QCOMPARE(d.color(), qRgba(0, 255, 0, 255)); // inválido: mantém a cor
        QCOMPARE(hex->text(), QStringLiteral("#00ff00"));
    }

    void controlsAreTouchSized()
    {
        TouchColorDialog d(qRgba(0, 0, 0, 255), QStringLiteral("Cor"), nullptr);
        d.resize(360, 640);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        for (const char* name : {"sv-square", "hue-bar", "alpha-bar", "hex-field", "old-color", "new-color"})
            QVERIFY2(part(d, name)->height() >= 48, name);
        for (QAbstractButton* b : d.findChildren<QAbstractButton*>())
            if (b->isVisible())
                QVERIFY2(b->height() >= 48, qPrintable(b->text()));
    }

    void oldColorRestoresInitial()
    {
        TouchColorDialog d(qRgba(1, 2, 3, 255), QStringLiteral("Cor"), nullptr);
        d.resize(400, 600);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        d.setColor(qRgba(200, 200, 200, 255));
        QWidget* old = part(d, "old-color");
        QTest::mouseClick(old, Qt::LeftButton, Qt::NoModifier, old->rect().center());
        QCOMPARE(d.color(), qRgba(1, 2, 3, 255));
    }
};

QTEST_MAIN(TstTouchColorDialog)
#include "tst_touchcolordialog.moc"
