#include "ThemeWidgets.h"

#include "Fonts.h"

#include <QDockWidget>
#include <QMainWindow>
#include <QPainter>
#include <QTest>
#include <QToolButton>

#include <cmath>

namespace {

Theme theme(const char* id)
{
    return *loadTheme(QStringLiteral(":/themes/") + QLatin1String(id), nullptr);
}

int distance(QRgb a, QRgb b)
{
    return std::abs(qRed(a) - qRed(b)) + std::abs(qGreen(a) - qGreen(b)) + std::abs(qBlue(a) - qBlue(b));
}

// Há um pixel perto de `color` dentro de `area` da imagem?
bool hasColor(const QImage& img, const QColor& color, QRect area = QRect(), int tolerance = 24)
{
    if (area.isNull())
        area = img.rect();
    area &= img.rect();
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x)
            if (distance(img.pixel(x, y), color.rgb()) < tolerance)
                return true;
    return false;
}

} // namespace

class TestThemeWidgets : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { registerBundledFonts(); }

    void pulseIntensityRange()
    {
        QCOMPARE(pulseIntensity(0.0, EffectsLevel::Off), 1.0);
        QCOMPARE(pulseIntensity(3.3, EffectsLevel::Off), 1.0);
        QVERIFY(std::abs(pulseIntensity(0.0, EffectsLevel::Full) - 0.775) < 1e-9);
        for (int i = 0; i < 200; ++i) {
            const double v = pulseIntensity(i * 0.037, EffectsLevel::Reduced);
            QVERIFY(v >= 0.55 - 1e-9 && v <= 1.0 + 1e-9);
        }
        QVERIFY(pulseIntensity(0.4, EffectsLevel::Full) != pulseIntensity(1.2, EffectsLevel::Full));
    }

    void titleInitialInThemeColor()
    {
        QMainWindow window;
        auto* dock = new QDockWidget(QStringLiteral("Paleta"), &window);
        window.addDockWidget(Qt::RightDockWidgetArea, dock);
        auto* bar = new DockTitleBar(dock);
        QCOMPARE(dock->titleBarWidget(), bar);
        window.resize(500, 300);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        bar->setTheme(theme("grimorio"));
        QImage img = bar->grab().toImage();
        const QRect firstThird(0, 0, img.width() / 3, img.height());
        QVERIFY2(hasColor(img, QColor(QStringLiteral("#e0434f")), firstThird), "inicial vermelha ausente");

        bar->setTheme(theme("cripta"));
        img = bar->grab().toImage();
        QVERIFY(!hasColor(img, QColor(QStringLiteral("#e0434f")), QRect(), 12));
        QVERIFY(bar->sizeHint().height() >= 34); // Jacquard 24 + 10
    }

    void titleShowsSkullOnlyInCripta()
    {
        QDockWidget dock(QStringLiteral("Camadas"));
        auto* bar = new DockTitleBar(&dock);
        bar->resize(240, bar->sizeHint().height());
        const QRect left(0, 0, 40, bar->height());
        const QColor bone(QStringLiteral("#e6dccb")); // osso da caveira da Cripta

        bar->setTheme(theme("cripta"));
        QVERIFY(hasColor(bar->grab().toImage(), bone, left, 6));
        bar->setTheme(theme("grimorio"));
        QVERIFY(!hasColor(bar->grab().toImage(), bone, left, 6));
    }

    void titleButtonsWork()
    {
        QMainWindow window;
        auto* dock = new QDockWidget(QStringLiteral("Pincel"), &window);
        dock->setWidget(new QWidget);
        window.addDockWidget(Qt::RightDockWidgetArea, dock);
        auto* bar = new DockTitleBar(dock);
        bar->setTheme(theme("cripta"));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto* floatButton = bar->findChild<QToolButton*>(QStringLiteral("floatButton"));
        auto* closeButton = bar->findChild<QToolButton*>(QStringLiteral("closeButton"));
        QVERIFY(floatButton && closeButton);
        floatButton->click();
        QVERIFY(dock->isFloating());
        floatButton->click();
        QVERIFY(!dock->isFloating());
        closeButton->click();
        QVERIFY(!dock->isVisible());
    }

    void logoPaintsName()
    {
        LogoWidget logo;
        logo.setTheme(theme("cripta"));
        QVERIFY(logo.sizeHint().width() > 80);
        logo.resize(logo.sizeHint());
        QVERIFY(hasColor(logo.grab().toImage(), QColor(QStringLiteral("#ffd27a")), QRect(), 12));
        logo.setTheme(theme("grimorio"));
        QVERIFY(hasColor(logo.grab().toImage(), QColor(QStringLiteral("#e3bd63")), QRect(), 12));
    }

    void pulseFollowsTarget()
    {
        QWidget parent;
        parent.resize(200, 200);
        auto* target = new QWidget(&parent);
        target->setGeometry(20, 30, 40, 40);
        auto* overlay = new PulseOverlay(&parent);
        parent.show();
        QVERIFY(QTest::qWaitForWindowExposed(&parent));

        overlay->setTarget(target);
        QCOMPARE(overlay->target(), target);
        QVERIFY(overlay->isVisible());
        QVERIFY(overlay->testAttribute(Qt::WA_TransparentForMouseEvents));
        QCOMPARE(overlay->geometry(), QRect(18, 28, 44, 44));
        target->setGeometry(100, 50, 30, 20);
        QCOMPARE(overlay->geometry(), QRect(98, 48, 34, 24));

        overlay->setIntensity(1.7);
        QCOMPARE(overlay->intensity(), 1.0);
        overlay->setIntensity(-1);
        QCOMPARE(overlay->intensity(), 0.0);

        overlay->setTarget(nullptr);
        QVERIFY(!overlay->isVisible());
    }

    void saveSamples()
    {
        const QString dir = qEnvironmentVariable("ARTLAB_SCREENSHOT_DIR");
        if (dir.isEmpty())
            QSKIP("defina ARTLAB_SCREENSHOT_DIR=<pasta> para gravar amostras");
        QImage sheet(320, 200, QImage::Format_ARGB32_Premultiplied);
        sheet.fill(QColor(0x30, 0x30, 0x30));
        QPainter p(&sheet);
        int y = 4;
        for (const char* id : {"cripta", "grimorio"}) {
            QDockWidget dock(QStringLiteral("Camadas"));
            auto* bar = new DockTitleBar(&dock);
            bar->setTheme(theme(id));
            bar->resize(300, bar->sizeHint().height());
            p.drawPixmap(4, y, bar->grab());
            y += bar->height() + 4;
            LogoWidget logo;
            logo.setTheme(theme(id));
            logo.resize(logo.sizeHint());
            p.fillRect(QRect(4, y, logo.width(), logo.height()), theme(id).color(QStringLiteral("menu")));
            p.drawPixmap(4, y, logo.grab());
            y += logo.height() + 8;
        }
        p.end();
        QVERIFY(sheet.scaled(sheet.size() * 2).save(dir + QStringLiteral("/titulos.png")));
    }
};

QTEST_MAIN(TestThemeWidgets)
#include "tst_themewidgets.moc"
