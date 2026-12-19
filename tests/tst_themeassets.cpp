#include "Fonts.h"

#include <QFile>
#include <QImage>
#include <QSet>
#include <QTest>

class TestThemeAssets : public QObject
{
    Q_OBJECT
private slots:
    void appIconPresent()
    {
        const QImage icon(QStringLiteral(":/app/artlab.png"));
        QCOMPARE(icon.size(), QSize(256, 256));
        const QImage img = icon.convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(qAlpha(img.pixel(0, 0)), 0); // cantos cortados
        QCOMPARE(qAlpha(img.pixel(255, 255)), 0);
        QCOMPARE(qAlpha(img.pixel(128, 128)), 255);
        QSet<QRgb> colors;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                colors.insert(img.pixel(x, y));
        QVERIFY2(colors.size() <= 8, qPrintable(QString::number(colors.size()))); // vizinho mais próximo, sem borrão
    }

    void fontsRegister()
    {
        const QStringList families = registerBundledFonts();
        QVERIFY2(families.contains(QStringLiteral("Pixelify Sans")), qPrintable(families.join(", ")));
        QVERIFY(families.contains(QStringLiteral("Jacquard 24")));
        QVERIFY(families.contains(QStringLiteral("Jacquarda Bastarda 9")));
        QCOMPARE(registerBundledFonts(), families);
    }

    void fontLicensesBundled()
    {
        for (const char* name : {"OFL-PixelifySans.txt", "OFL-Jacquard24.txt", "OFL-JacquardaBastarda9.txt"}) {
            QFile f(QStringLiteral(":/fonts/") + QLatin1String(name));
            QVERIFY2(f.open(QIODevice::ReadOnly), name);
            QVERIFY(f.readAll().contains("SIL Open Font License"));
        }
    }

    void themeImages_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QSize>("size");
        for (const char* id : {"cripta", "grimorio"}) {
            const QString dir = QStringLiteral(":/themes/") + QLatin1String(id) + QLatin1Char('/');
            const bool cripta = QLatin1String(id) == QLatin1String("cripta");
            auto row = [&](const QString& file, QSize size) {
                QTest::newRow(qPrintable(QLatin1String(id) + QLatin1Char('/') + file)) << dir + file << size;
            };
            row(QStringLiteral("backdrop.png"), cripta ? QSize(128, 64) : QSize(128, 128));
            row(QStringLiteral("panel.png"), QSize(48, 48));
            row(QStringLiteral("title.png"), QSize(48, 32));
            row(QStringLiteral("button.png"), QSize(24, 24));
            row(QStringLiteral("skull.png"), QSize(20, 20));
            for (const char* key : {"pencil", "eraser", "bucket", "line", "rectangle", "ellipse", "select", "move",
                                    "eyedropper", "wand", "lasso", "gradient"}) {
                row(QStringLiteral("icons/%1.png").arg(QLatin1String(key)), QSize(32, 32));
                row(QStringLiteral("icons/%1@2x.png").arg(QLatin1String(key)), QSize(64, 64));
            }
        }
    }

    void themeImages()
    {
        QFETCH(QString, path);
        QFETCH(QSize, size);
        const QImage image(path);
        QVERIFY2(!image.isNull(), qPrintable(path));
        QCOMPARE(image.size(), size);
        if (path.contains(QLatin1String("/icons/")))
            QCOMPARE(qAlpha(image.pixel(0, 0)), 0);
    }
};

QTEST_MAIN(TestThemeAssets)
#include "tst_themeassets.moc"
