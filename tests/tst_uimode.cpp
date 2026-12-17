#include <QtTest>

#include <QSettings>
#include <QStandardPaths>

#include "MainWindow.h"
#include "Theme.h"
#include "ThemeManager.h"
#include "UiMode.h"

class TstUiMode : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        // Sem organização, o QSettings do Windows não lê nem grava nada.
        QCoreApplication::setOrganizationName(QStringLiteral("ArtLab-teste"));
        QCoreApplication::setApplicationName(QStringLiteral("ArtLab-teste"));
        QStandardPaths::setTestModeEnabled(true);
    }

    void init() { QSettings().clear(); }

    void defaultIsClassic() { QCOMPARE(loadInterfaceMode(), InterfaceMode::Classic); }

    void saveAndLoadRoundTrip()
    {
        for (InterfaceMode mode : {InterfaceMode::Touch, InterfaceMode::Classic}) {
            saveInterfaceMode(mode);
            QCOMPARE(loadInterfaceMode(), mode);
        }
        saveInterfaceMode(InterfaceMode::Touch);
        QCOMPARE(QSettings().value(QStringLiteral("interface/modo")).toString(), QStringLiteral("toque"));
        saveInterfaceMode(InterfaceMode::Classic);
        QCOMPARE(QSettings().value(QStringLiteral("interface/modo")).toString(), QStringLiteral("classica"));
        QSettings().setValue(QStringLiteral("interface/modo"), QStringLiteral("lixo"));
        QCOMPARE(loadInterfaceMode(), InterfaceMode::Classic);
        // A antiga "Automática" (era toque só no Android) abre a janela clássica.
        QSettings().setValue(QStringLiteral("interface/modo"), QStringLiteral("automatica"));
        QCOMPARE(loadInterfaceMode(), InterfaceMode::Classic);
    }

    void penOnlyDefaultsFalse()
    {
        QVERIFY(!loadPenOnly());
        savePenOnly(true);
        QVERIFY(loadPenOnly());
        QVERIFY(QSettings().value(QStringLiteral("interface/so_caneta")).toBool());
    }

    void optionsFromSettings()
    {
        saveInterfaceMode(InterfaceMode::Touch);
        const MainWindowOptions o = MainWindowOptions::fromSettings();
        QVERIFY(o.touch);
        saveInterfaceMode(InterfaceMode::Classic);
        QVERIFY(!MainWindowOptions::fromSettings().touch);
    }

    void mainWindowKeepsOptions()
    {
        MainWindowOptions touch;
        touch.touch = true;
        MainWindow w(nullptr, touch);
        QVERIFY(w.options().touch);
        QVERIFY(touchUi());
        QCOMPARE(w.themes()->effectsLevel(), EffectsLevel::Full);
        setTouchUi(false);
    }

    void touchUiIsGlobal()
    {
        setTouchUi(true);
        QVERIFY(touchUi());
        setTouchUi(false);
        QVERIFY(!touchUi());
    }
};

QTEST_MAIN(TstUiMode)
#include "tst_uimode.moc"
