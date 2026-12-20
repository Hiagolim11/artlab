#include "ApiKeyStore.h"
#include "PixelLabClient.h"
#include "PreferencesDialog.h"
#include "TestApiServer.h"
#include "ThemeManager.h"
#include "UiMode.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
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
        QVERIFY(!d.findChild<QRadioButton*>(QStringLiteral("ui-auto")));
        auto* touch = d.findChild<QRadioButton*>(QStringLiteral("ui-touch"));
        auto* classic = d.findChild<QRadioButton*>(QStringLiteral("ui-classic"));
        QVERIFY(touch && classic);
        QVERIFY(classic->isChecked());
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
        QCOMPARE(loadInterfaceMode(), InterfaceMode::Classic);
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

    void withoutServicesNoAiTab()
    {
        PreferencesDialog d(themes_.get());
        QVERIFY(!d.findChild<QLineEdit*>(QStringLiteral("ai-key")));
        auto* tabs = d.findChild<QTabWidget*>();
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), 1);
        QCOMPARE(tabs->tabText(0), QStringLiteral("Aparência"));
    }

    void aiTabSavesKeyOnApply()
    {
        ApiKeyStore keys(ApiKeyStore::memoryBackend());
        keys.forget();
        PixelLabClient client;
        PreferencesDialog d(themes_.get());
        d.setAiServices(&keys, &client);
        auto* tabs = d.findChild<QTabWidget*>();
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(tabs->tabText(1), QStringLiteral("IA"));
        d.showAiTab();
        QCOMPARE(tabs->currentIndex(), 1);
        auto* key = d.findChild<QLineEdit*>(QStringLiteral("ai-key"));
        QVERIFY(key);
        QCOMPARE(key->echoMode(), QLineEdit::Password);
        QCOMPARE(key->placeholderText(), QStringLiteral("Cole aqui a chave do PixelLab"));
        QCOMPARE(d.findChild<QLabel*>(QStringLiteral("ai-status"))->text(), QStringLiteral("Nenhuma chave."));
        QVERIFY(labels(d).contains(QStringLiteral("PixelLab")));
        key->setText(QStringLiteral("  pl-new \n"));
        button(d, QStringLiteral("Aplicar"))->click();
        QCOMPARE(keys.key(), QStringLiteral("pl-new"));
        keys.forget();
    }

    void aiCancelKeepsKey()
    {
        ApiKeyStore keys(ApiKeyStore::memoryBackend());
        keys.setKey(QStringLiteral("pl-old"));
        PixelLabClient client;
        PreferencesDialog d(themes_.get());
        d.setAiServices(&keys, &client);
        auto* key = d.findChild<QLineEdit*>(QStringLiteral("ai-key"));
        QCOMPARE(key->text(), QStringLiteral("pl-old"));
        QCOMPARE(d.findChild<QLabel*>(QStringLiteral("ai-status"))->text(),
                 QStringLiteral("Chave salva no cofre do sistema."));
        key->setText(QStringLiteral("pl-other"));
        button(d, QStringLiteral("Cancelar"))->click();
        QCOMPARE(keys.key(), QStringLiteral("pl-old"));
        keys.forget();
    }

    // O cofre do sistema responde depois (às vezes pede a senha do chaveiro): a chave chega com o diálogo aberto.
    void aiLateKeyNotForgotten()
    {
        struct LateBackend : ApiKeyStore::Backend
        {
            std::function<void(bool, const QString&)>* pending;
            QString* stored;
            void read(std::function<void(bool, const QString&)> done) override { *pending = std::move(done); }
            void write(const QString& key, std::function<void(bool)> done) override
            {
                *stored = key;
                done(true);
            }
            void remove(std::function<void(bool)> done) override
            {
                stored->clear();
                done(true);
            }
        };
        std::function<void(bool, const QString&)> pending;
        QString stored = QStringLiteral("pl-saved");
        auto backend = std::make_unique<LateBackend>();
        backend->pending = &pending;
        backend->stored = &stored;
        ApiKeyStore keys(std::move(backend));
        keys.load();
        PixelLabClient client;
        PreferencesDialog d(themes_.get());
        d.setAiServices(&keys, &client);
        auto* key = d.findChild<QLineEdit*>(QStringLiteral("ai-key"));
        QCOMPARE(key->text(), QString());
        QVERIFY(pending);
        pending(true, QStringLiteral("pl-saved"));
        QCOMPARE(key->text(), QStringLiteral("pl-saved")); // campo não editado acompanha a chave que chegou
        QCOMPARE(d.findChild<QLabel*>(QStringLiteral("ai-status"))->text(),
                 QStringLiteral("Chave salva no cofre do sistema."));
        button(d, QStringLiteral("Aplicar"))->click();
        QCOMPARE(keys.key(), QStringLiteral("pl-saved"));
        QCOMPARE(stored, QStringLiteral("pl-saved"));
    }

    void aiEditedFieldKeptWhenKeyArrives()
    {
        struct LateBackend : ApiKeyStore::Backend
        {
            std::function<void(bool, const QString&)>* pending;
            void read(std::function<void(bool, const QString&)> done) override { *pending = std::move(done); }
            void write(const QString&, std::function<void(bool)> done) override { done(true); }
            void remove(std::function<void(bool)> done) override { done(true); }
        };
        std::function<void(bool, const QString&)> pending;
        auto backend = std::make_unique<LateBackend>();
        backend->pending = &pending;
        ApiKeyStore keys(std::move(backend));
        keys.load();
        PixelLabClient client;
        PreferencesDialog d(themes_.get());
        d.setAiServices(&keys, &client);
        auto* key = d.findChild<QLineEdit*>(QStringLiteral("ai-key"));
        key->setText(QStringLiteral("pl-typed"));
        pending(true, QStringLiteral("pl-saved"));
        QCOMPARE(key->text(), QStringLiteral("pl-typed")); // o que a pessoa colou não some
        button(d, QStringLiteral("Aplicar"))->click();
        QCOMPARE(keys.key(), QStringLiteral("pl-typed"));
    }

    void aiTestShowsBalance()
    {
        TestApiServer server;
        QVERIFY(server.listen());
        server.on(QStringLiteral("GET /v2/balance"),
                  {{200, R"({"credits":{"usd":10.5},"subscription":{"status":"active","plan":"Tier 2","generations":450,"total":2000}})"}});
        ApiKeyStore keys(ApiKeyStore::memoryBackend());
        keys.forget();
        PixelLabClient client;
        client.setBaseUrl(server.base());
        PreferencesDialog d(themes_.get());
        d.setAiServices(&keys, &client);
        d.findChild<QLineEdit*>(QStringLiteral("ai-key"))->setText(QStringLiteral("pl-t"));
        d.findChild<QPushButton*>(QStringLiteral("ai-test"))->click();
        auto* status = d.findChild<QLabel*>(QStringLiteral("ai-status"));
        QTRY_COMPARE(status->text(), QStringLiteral("Funciona! Restam 450 gerações."));
        QCOMPARE(server.requests.first().headers.value("authorization"), QByteArray("Bearer pl-t"));
        QVERIFY(!keys.hasKey()); // testar não grava
    }

    void aiTestShowsError()
    {
        TestApiServer server;
        QVERIFY(server.listen());
        server.on(QStringLiteral("GET /v2/balance"), {{401, R"({"detail":"Invalid token"})"}});
        ApiKeyStore keys(ApiKeyStore::memoryBackend());
        keys.forget();
        PixelLabClient client;
        client.setBaseUrl(server.base());
        PreferencesDialog d(themes_.get());
        d.setAiServices(&keys, &client);
        d.findChild<QLineEdit*>(QStringLiteral("ai-key"))->setText(QStringLiteral("pl-bad"));
        d.findChild<QPushButton*>(QStringLiteral("ai-test"))->click();
        QTRY_COMPARE(d.findChild<QLabel*>(QStringLiteral("ai-status"))->text(), pixelLabHttpError(401, {}));
    }

    void aiForgetClears()
    {
        ApiKeyStore keys(ApiKeyStore::memoryBackend());
        keys.setKey(QStringLiteral("pl-old"));
        PixelLabClient client;
        PreferencesDialog d(themes_.get());
        d.setAiServices(&keys, &client);
        auto* forget = d.findChild<QPushButton*>(QStringLiteral("ai-forget"));
        QCOMPARE(forget->text(), QStringLiteral("Esquecer chave"));
        QCOMPARE(d.findChild<QPushButton*>(QStringLiteral("ai-test"))->text(), QStringLiteral("Testar"));
        forget->click();
        QVERIFY(!keys.hasKey());
        QVERIFY(d.findChild<QLineEdit*>(QStringLiteral("ai-key"))->text().isEmpty());
        QCOMPARE(d.findChild<QLabel*>(QStringLiteral("ai-status"))->text(), QStringLiteral("Nenhuma chave."));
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
            ApiKeyStore keys(ApiKeyStore::memoryBackend());
            keys.setKey(QStringLiteral("pl-exemplo"));
            PixelLabClient client;
            PreferencesDialog ai(themes_.get());
            ai.setAiServices(&keys, &client);
            ai.showAiTab();
            ai.show();
            QVERIFY(QTest::qWaitForWindowExposed(&ai));
            QVERIFY(ai.grab().save(dir + QStringLiteral("/preferencias-ia-%1.png").arg(QLatin1String(id))));
            keys.forget();
        }
    }
};

QTEST_MAIN(TestPreferencesDialog)
#include "tst_preferencesdialog.moc"
