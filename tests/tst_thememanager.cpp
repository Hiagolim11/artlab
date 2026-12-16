#include "ThemeManager.h"

#include <cstdlib>

#include <QApplication>
#include <QFont>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

namespace {

// Copia um tema embutido para `parent/<pasta>` trocando id e nome.
void copyTheme(const QString& from, const QString& parent, const QString& folder, const QString& id,
               const QString& name)
{
    const QString src = QStringLiteral(":/themes/") + from;
    const QString dst = parent + QLatin1Char('/') + folder;
    QDirIterator it(src, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString file = it.next();
        const QString target = dst + file.mid(src.size());
        QDir().mkpath(QFileInfo(target).path());
        QFile::copy(file, target);
        QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner);
    }
    QFile f(dst + QStringLiteral("/theme.json"));
    f.open(QIODevice::ReadOnly);
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("name"), name);
    f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    f.write(QJsonDocument(o).toJson());
}

QStringList names(const ThemeManager& m)
{
    QStringList out;
    for (const Theme* t : m.themes())
        out << t->name;
    return out;
}

} // namespace

class TestThemeManager : public QObject
{
    Q_OBJECT
private:
    std::unique_ptr<QTemporaryDir> userDir_;

private slots:
    void initTestCase()
    {
        // Sem organização, o QSettings do Windows não lê nem grava nada.
        QCoreApplication::setOrganizationName(QStringLiteral("ArtLab-teste"));
        QCoreApplication::setApplicationName(QStringLiteral("ArtLab-teste"));
        QStandardPaths::setTestModeEnabled(true);
    }

    void init()
    {
        QSettings().clear();
        userDir_ = std::make_unique<QTemporaryDir>();
    }

    void defaultsToCripta()
    {
        ThemeManager m(nullptr, userDir_->path());
        QCOMPARE(m.current().id, QStringLiteral("cripta"));
        QCOMPARE(m.effectsLevel(), EffectsLevel::Full);
        QCOMPARE(names(m), (QStringList{"Cripta de Pedra", "Grimório Sangrento"}));
        QVERIFY(qApp->styleSheet().contains(QStringLiteral("#f2a43c")));
        QCOMPARE(QApplication::palette().color(QPalette::Highlight), QColor(QStringLiteral("#f2a43c")));
        QCOMPARE(QApplication::font().family(), QStringLiteral("Pixelify Sans"));
        QCOMPARE(QApplication::font().pixelSize(), 15);
        QVERIFY(m.loadErrors().isEmpty());
    }

    void labelTextUsesThemeTextColor()
    {
        ThemeManager m(nullptr, userDir_->path());
        for (const char* id : {"cripta", "grimorio"}) {
            QVERIFY(m.setTheme(QLatin1String(id)));
            QLabel label(QStringLiteral("MMMM"));
            QFont big = label.font();
            big.setPixelSize(48); // hastes largas: o miolo da letra sai na cor cheia em qualquer suavização
            label.setFont(big);
            label.show();
            QVERIFY(QTest::qWaitForWindowExposed(&label));
            const QImage img = label.grab().toImage();
            const QColor want = m.current().color(QStringLiteral("text"));
            auto near = [&](QRgb p) {
                return std::abs(qRed(p) - want.red()) <= 24 && std::abs(qGreen(p) - want.green()) <= 24
                       && std::abs(qBlue(p) - want.blue()) <= 24;
            };
            bool found = false;
            for (int y = 0; y < img.height() && !found; ++y)
                for (int x = 0; x < img.width() && !found; ++x)
                    found = near(img.pixel(x, y));
            QVERIFY2(found, id);
        }
    }

    void setThemeAppliesAndPersists()
    {
        {
            ThemeManager m(nullptr, userDir_->path());
            QSignalSpy spy(&m, &ThemeManager::themeChanged);
            QVERIFY(m.setTheme(QStringLiteral("grimorio")));
            QCOMPARE(spy.count(), 1);
            QVERIFY(m.setTheme(QStringLiteral("grimorio"))); // igual: sem sinal
            QCOMPARE(spy.count(), 1);
            QCOMPARE(m.current().id, QStringLiteral("grimorio"));
            QVERIFY(qApp->styleSheet().contains(QStringLiteral("#e0434f")));
            QCOMPARE(QSettings().value(QStringLiteral("aparencia/tema")).toString(), QStringLiteral("grimorio"));
        }
        ThemeManager again(nullptr, userDir_->path());
        QCOMPARE(again.current().id, QStringLiteral("grimorio"));
    }

    void unknownSavedThemeFallsBack()
    {
        QSettings().setValue(QStringLiteral("aparencia/tema"), QStringLiteral("sumiu"));
        ThemeManager m(nullptr, userDir_->path());
        QCOMPARE(m.current().id, QStringLiteral("cripta"));
    }

    void setUnknownThemeFails()
    {
        ThemeManager m(nullptr, userDir_->path());
        QSignalSpy spy(&m, &ThemeManager::themeChanged);
        QVERIFY(!m.setTheme(QStringLiteral("nada")));
        QCOMPARE(spy.count(), 0);
        QCOMPARE(m.current().id, QStringLiteral("cripta"));
    }

    void userThemeLoaded()
    {
        copyTheme(QStringLiteral("grimorio"), userDir_->path(), QStringLiteral("meu"), QStringLiteral("meu-tema"),
                  QStringLiteral("Meu Tema"));
        ThemeManager m(nullptr, userDir_->path());
        QCOMPARE(names(m), (QStringList{"Cripta de Pedra", "Grimório Sangrento", "Meu Tema"}));
        QVERIFY(m.setTheme(QStringLiteral("meu-tema")));
        QVERIFY(qApp->styleSheet().contains(QDir::fromNativeSeparators(userDir_->path()) + QStringLiteral("/meu/panel.png")));
    }

    void userThemeInFolderWithSpacesDrawsPanels()
    {
        // No Windows a pasta do usuário costuma ter espaço ("C:/Users/João Silva/…").
        QDir(userDir_->path()).mkpath(QStringLiteral("João Silva"));
        const QString parent = userDir_->path() + QStringLiteral("/João Silva");
        copyTheme(QStringLiteral("grimorio"), parent, QStringLiteral("meu tema"), QStringLiteral("meu-tema"),
                  QStringLiteral("Meu Tema"));
        ThemeManager m(nullptr, parent);
        for (const char* id : {"grimorio", "meu-tema"}) {
            QVERIFY(m.setTheme(QLatin1String(id)));
            const QImage panel(m.current().path(QStringLiteral("panel.png")));
            QVERIFY(!panel.isNull());
            QWidget w;
            w.setProperty("artlabPanel", true);
            w.setAttribute(Qt::WA_StyledBackground, true);
            w.resize(96, 96);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            const QImage shot = w.grab().toImage();
            // O canto do 9-slice sai 1:1: o pixel opaco do canto da peça aparece igual na tela.
            const QPoint p(m.current().panelSlice / 2, m.current().panelSlice / 2);
            QVERIFY(qAlpha(panel.pixel(p)) == 255);
            QVERIFY2((shot.pixel(p) & 0xffffff) == (panel.pixel(p) & 0xffffff), id);
        }
    }

    void brokenUserThemesSkipped()
    {
        QDir(userDir_->path()).mkpath(QStringLiteral("quebrado"));
        QFile f(userDir_->path() + QStringLiteral("/quebrado/theme.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ nada");
        f.close();
        copyTheme(QStringLiteral("cripta"), userDir_->path(), QStringLiteral("copia"), QStringLiteral("cripta"),
                  QStringLiteral("Outra Cripta"));
        copyTheme(QStringLiteral("cripta"), userDir_->path(), QStringLiteral("bom"), QStringLiteral("bom"),
                  QStringLiteral("Bom"));
        ThemeManager m(nullptr, userDir_->path());
        QCOMPARE(names(m), (QStringList{"Cripta de Pedra", "Grimório Sangrento", "Bom"}));
        const QStringList errors = m.loadErrors();
        QCOMPARE(errors.size(), 2);
        QVERIFY(errors.join(QLatin1Char('\n')).contains(QStringLiteral("quebrado: theme.json inválido")));
        QVERIFY(errors.join(QLatin1Char('\n'))
                    .contains(QStringLiteral("copia: Já existe um tema com o identificador \"cripta\".")));
    }

    void levelPersists()
    {
        {
            ThemeManager m(nullptr, userDir_->path());
            QSignalSpy spy(&m, &ThemeManager::effectsLevelChanged);
            m.setEffectsLevel(EffectsLevel::Reduced);
            m.setEffectsLevel(EffectsLevel::Reduced);
            QCOMPARE(spy.count(), 1);
            QCOMPARE(QSettings().value(QStringLiteral("aparencia/efeitos")).toString(), QStringLiteral("reduzidos"));
        }
        {
            ThemeManager m(nullptr, userDir_->path());
            QCOMPARE(m.effectsLevel(), EffectsLevel::Reduced);
        }
        QSettings().setValue(QStringLiteral("aparencia/efeitos"), QStringLiteral("turbo"));
        ThemeManager m(nullptr, userDir_->path());
        QCOMPARE(m.effectsLevel(), EffectsLevel::Full);
    }

    void clockRunsOnlyWhenNeeded()
    {
        ThemeManager m(nullptr, userDir_->path());
        QVERIFY(m.clockRunning());
        m.setEffectsLevel(EffectsLevel::Off);
        QVERIFY(!m.clockRunning());
        m.setEffectsLevel(EffectsLevel::Reduced);
        QVERIFY(m.clockRunning());
        m.setPaused(true);
        QVERIFY(!m.clockRunning());
        m.setPaused(false);
        QVERIFY(m.clockRunning());
    }

    void defaultLevelUsedWithoutSetting()
    {
        {
            ThemeManager m(nullptr, userDir_->path(), EffectsLevel::Reduced);
            QCOMPARE(m.effectsLevel(), EffectsLevel::Reduced);
        }
        QSettings().setValue(QStringLiteral("aparencia/efeitos"), QStringLiteral("completos"));
        ThemeManager m(nullptr, userDir_->path(), EffectsLevel::Reduced);
        QCOMPARE(m.effectsLevel(), EffectsLevel::Full);
    }

    void tickAdvances()
    {
        ThemeManager m(nullptr, userDir_->path());
        QSignalSpy spy(&m, &ThemeManager::tick);
        QTest::qWait(300);
        QVERIFY2(spy.count() >= 2, qPrintable(QString::number(spy.count())));
        QVERIFY(spy.last().at(0).toDouble() > spy.first().at(0).toDouble());
        m.setEffectsLevel(EffectsLevel::Off);
        spy.clear();
        QTest::qWait(150);
        QCOMPARE(spy.count(), 0);
    }
};

QTEST_MAIN(TestThemeManager)
#include "tst_thememanager.moc"
