#include "PreferencesDialog.h"
#include "ThemeManager.h"
#include "UiMode.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestPreferencesDialog : public QObject
{
    Q_OBJECT
private:
    std::unique_ptr<QTemporaryDir> userDir_;
    std::unique_ptr<ThemeManager> themes_;

    static QPushButton* button(QDialog& d, const QString& text)
    {
        for (QPushButton* b : d.findChildren<QPushButton*>())
            if (b->text() == text)
                return b;
        return nullptr;
    }
    static QStringList labels(QDialog& d)
    {
        QStringList out;
        for (QLabel* l : d.findChildren<QLabel*>())
            out << l->text();
        return out;
    }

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
        themes_ = std::make_unique<ThemeManager>(nullptr, userDir_->path());
    }

    void cleanup() { themes_.reset(); }

    void reflectsCurrentState()
    {
        themes_->setTheme(QStringLiteral("grimorio"));
        themes_->setEffectsLevel(EffectsLevel::Reduced);
        PreferencesDialog d(themes_.get());
        auto* grimorio = d.findChild<ThemeCard*>(QStringLiteral("card-grimorio"));
        auto* cripta = d.findChild<ThemeCard*>(QStringLiteral("card-cripta"));
        QVERIFY(grimorio && cripta);
        QVERIFY(grimorio->isChecked());
        QVERIFY(grimorio->inUse());
        QVERIFY(!cripta->isChecked());
        QVERIFY(!cripta->inUse());
        QVERIFY(d.findChild<QRadioButton*>(QStringLiteral("effectsReduced"))->isChecked());
        QCOMPARE(d.selectedTheme(), QStringLiteral("grimorio"));
        QCOMPARE(d.selectedLevel(), EffectsLevel::Reduced);
        QCOMPARE(grimorio->sizeHint(), QSize(300, 150));
    }

    void applyChangesThemeAndLevel()
    {
        PreferencesDialog d(themes_.get());
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QTest::mouseClick(d.findChild<ThemeCard*>(QStringLiteral("card-grimorio")), Qt::LeftButton);
        d.findChild<QRadioButton*>(QStringLiteral("effectsOff"))->click();
        QCOMPARE(d.selectedTheme(), QStringLiteral("grimorio"));
        QCOMPARE(themes_->current().id, QStringLiteral("cripta")); // só muda ao aplicar
        button(d, QStringLiteral("Aplicar"))->click();
        QCOMPARE(d.result(), int(QDialog::Accepted));
        QCOMPARE(themes_->current().id, QStringLiteral("grimorio"));
        QCOMPARE(themes_->effectsLevel(), EffectsLevel::Off);
    }

    void interfaceChoicePersists()
    {
        PreferencesDialog d(themes_.get());
        auto* autoRadio = d.findChild<QRadioButton*>(QStringLiteral("ui-auto"));
        auto* touch = d.findChild<QRadioButton*>(QStringLiteral("ui-touch"));
        auto* classic = d.findChild<QRadioButton*>(QStringLiteral("ui-classic"));
        QVERIFY(autoRadio && touch && classic);
        QVERIFY(autoRadio->isChecked());
        QCOMPARE(autoRadio->text(), QStringLiteral("Automática"));
        QCOMPARE(classic->text(), QStringLiteral("Clássica"));
        QCOMPARE(touch->text(), QStringLiteral("Toque"));
        touch->click();
        button(d, QStringLiteral("Aplicar"))->click();
        QCOMPARE(loadInterfaceMode(), InterfaceMode::Touch);
        PreferencesDialog again(themes_.get());
        QVERIFY(again.findChild<QRadioButton*>(QStringLiteral("ui-touch"))->isChecked());
    }

    void penOnlyPersists()
    {
        PreferencesDialog d(themes_.get());
        auto* pen = d.findChild<QCheckBox*>(QStringLiteral("pen-only"));
        QVERIFY(pen);
        QCOMPARE(pen->text(), QStringLiteral("Desenhar só com a caneta"));
        QVERIFY(!pen->isChecked());
        pen->click();
        button(d, QStringLiteral("Aplicar"))->click();
        QVERIFY(loadPenOnly());
        PreferencesDialog again(themes_.get());
        QVERIFY(again.findChild<QCheckBox*>(QStringLiteral("pen-only"))->isChecked());
    }

    void noteExplainsRestart()
    {
        PreferencesDialog d(themes_.get());
        QVERIFY(labels(d).contains(QStringLiteral("Vale ao abrir o ArtLab de novo.")));
        QVERIFY(labels(d).contains(QStringLiteral("Interface")));
    }

    void cancelKeepsInterface()
    {
        PreferencesDialog d(themes_.get());
        d.findChild<QRadioButton*>(QStringLiteral("ui-touch"))->click();
        d.findChild<QCheckBox*>(QStringLiteral("pen-only"))->click();
        button(d, QStringLiteral("Cancelar"))->click();
        QCOMPARE(loadInterfaceMode(), InterfaceMode::Automatic);
        QVERIFY(!loadPenOnly());
    }

    void cancelChangesNothing()
    {
        PreferencesDialog d(themes_.get());
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        QTest::mouseClick(d.findChild<ThemeCard*>(QStringLiteral("card-grimorio")), Qt::LeftButton);
        d.findChild<QRadioButton*>(QStringLiteral("effectsReduced"))->click();
        button(d, QStringLiteral("Cancelar"))->click();
        QCOMPARE(d.result(), int(QDialog::Rejected));
        QCOMPARE(themes_->current().id, QStringLiteral("cripta"));
        QCOMPARE(themes_->effectsLevel(), EffectsLevel::Full);
    }

    void textsMatchSpec()
    {
        PreferencesDialog d(themes_.get());
        QCOMPARE(d.windowTitle(), QStringLiteral("Preferências"));
        const QStringList texts = labels(d);
        for (const char* t : {"Aparência", "Tema", "Efeitos visuais", "Troca na hora, sem reiniciar. Também em Ver › Tema.",
                              "Tochas, brasas, sangue, velas e brilhos animados.", "Só brilhos suaves, sem partículas.",
                              "Interface parada, mesmo visual."})
            QVERIFY2(texts.contains(QString::fromUtf8(t)), t);
        QCOMPARE(d.findChild<QRadioButton*>(QStringLiteral("effectsFull"))->text(), QStringLiteral("Completos"));
        QCOMPARE(d.findChild<QRadioButton*>(QStringLiteral("effectsReduced"))->text(), QStringLiteral("Reduzidos"));
        QCOMPARE(d.findChild<QRadioButton*>(QStringLiteral("effectsOff"))->text(), QStringLiteral("Desligados"));
        auto* cripta = d.findChild<ThemeCard*>(QStringLiteral("card-cripta"));
        QCOMPARE(cripta->themeId(), QStringLiteral("cripta"));
        QCOMPARE(cripta->text(), QStringLiteral("Cripta de Pedra"));
        QCOMPARE(cripta->toolTip(), QStringLiteral("Pedra, tochas tremulando, brasas e correntes."));
        QVERIFY(button(d, QStringLiteral("Aplicar")));
        QVERIFY(button(d, QStringLiteral("Cancelar")));
    }

    void saveSample()
    {
        const QString dir = qEnvironmentVariable("ARTLAB_SCREENSHOT_DIR");
        if (dir.isEmpty())
            QSKIP("defina ARTLAB_SCREENSHOT_DIR=<pasta> para gravar a captura");
        for (const char* id : {"cripta", "grimorio"}) {
            themes_->setTheme(QLatin1String(id));
            PreferencesDialog d(themes_.get());
            d.show();
            QVERIFY(QTest::qWaitForWindowExposed(&d));
            QVERIFY(d.grab().save(dir + QStringLiteral("/preferencias-%1.png").arg(QLatin1String(id))));
        }
    }
};

QTEST_MAIN(TestPreferencesDialog)
#include "tst_preferencesdialog.moc"
