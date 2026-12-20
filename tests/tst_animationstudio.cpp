#include <QtTest>

#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>

#include "AnimationStudio.h"
#include "ApiKeyStore.h"
#include "Document.h"
#include "PixelLabClient.h"
#include "Sprite.h"
#include "StudioOps.h"
#include "TestApiServer.h"
#include "ThemeManager.h"

#include <QTemporaryDir>

namespace {

const QRgb kRed = qRgb(255, 0, 0);
const QRgb kBlack = qRgb(0, 0, 0);

std::unique_ptr<Document> makeDocument()
{
    auto sp = Sprite::create(40, 40);
    QImage& cel = sp->ensureCel(0, 0);
    for (int y = 10; y < 30; ++y)
        for (int x = 14; x < 26; ++x)
            cel.setPixel(x, y, qRgba(255, 0, 0, 255));
    sp->palette().setColors({kBlack, kRed});
    return std::make_unique<Document>(std::move(sp));
}

QJsonObject imageJson(const QImage& img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return QJsonObject{{"type", "base64"}, {"base64", QString::fromLatin1(bytes.toBase64())}, {"format", "png"}};
}

// Quadro 20×20 transparente com um pixel quase vermelho em (0,0).
QImage resultFrame()
{
    QImage img(20, 20, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    img.setPixel(0, 0, qRgba(240, 20, 10, 255));
    return img;
}

QByteArray completed()
{
    const QJsonArray list{imageJson(resultFrame()), imageJson(resultFrame())};
    return QJsonDocument(QJsonObject{{"id", "j1"},
                                     {"status", "completed"},
                                     {"usage", QJsonObject{{"type", "generations"}, {"generations", 1}}},
                                     {"last_response", QJsonObject{{"images", list}}}})
        .toJson(QJsonDocument::Compact);
}

const QByteArray kSubmitted = R"({"background_job_id":"j1","status":"processing"})";
const QByteArray kProcessing = R"({"id":"j1","status":"processing"})";
const QByteArray kBalance = R"({"credits":{"usd":0},"subscription":{"status":"active","plan":"Free","generations":12,"total":40}})";

} // namespace

class TstAnimationStudio : public QObject
{
    Q_OBJECT

    std::unique_ptr<TestApiServer> server;
    std::unique_ptr<ApiKeyStore> keys;
    std::unique_ptr<PixelLabClient> client;
    std::unique_ptr<Document> doc;
    std::unique_ptr<AnimationStudio> studio;
    int confirms = 0;
    bool accept = true;
    QString lastCostText;
    QStringList errors;

    template<typename T>
    T* child(const QString& name)
    {
        T* w = studio->findChild<T*>(name);
        if (!w)
            qWarning("faltou %s", qPrintable(name));
        return w;
    }
    void serveJob(QList<TestApiServer::Reply> polls)
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("POST /v2/animate-pixminimax"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"), std::move(polls));
        server->on(QStringLiteral("DELETE /v2/background-jobs/j1"), {{200, "{}"}});
    }
    QJsonObject lastPostBody()
    {
        for (int i = server->requests.size() - 1; i >= 0; --i)
            if (server->requests[i].method == "POST")
                return QJsonDocument::fromJson(server->requests[i].body).object();
        return {};
    }
    void generateWalk()
    {
        serveJob({{200, completed()}});
        child<QToolButton>(QStringLiteral("studio-action-andar"))->click();
        auto* gen = child<QPushButton>(QStringLiteral("studio-generate-ai"));
        QVERIFY2(gen->isEnabled(), qPrintable(child<QLabel>(QStringLiteral("studio-ai-reason"))->text()));
        gen->click();
        QTRY_COMPARE(int(studio->takes().size()), 1);
    }

private slots:
    void init()
    {
        server = std::make_unique<TestApiServer>();
        QVERIFY(server->listen());
        server->on(QStringLiteral("GET /v2/balance"), {{200, kBalance}});
        keys = std::make_unique<ApiKeyStore>(ApiKeyStore::memoryBackend());
        keys->setKey(QStringLiteral("pl-k"));
        client = std::make_unique<PixelLabClient>();
        client->setBaseUrl(server->base());
        client->setPollInterval(20);
        doc = makeDocument();
        studio = std::make_unique<AnimationStudio>(keys.get(), client.get());
        confirms = 0;
        accept = true;
        errors.clear();
        studio->confirmCost = [this](const QString& text) {
            ++confirms;
            lastCostText = text;
            return accept;
        };
        studio->showError = [this](const QString& m) { errors << m; };
        studio->setDocument(doc.get());
        studio->setCurrentLayer(0);
    }
    void cleanup()
    {
        studio.reset();
        client.reset();
        keys->forget();
        keys.reset();
        doc.reset();
        server.reset();
    }

    void showsBalance()
    {
        QTest::qWait(50);
        QCOMPARE(server->count(QStringLiteral("GET /v2/balance")), 0); // fechado, não fala com o PixelLab
        studio->show();
        QVERIFY(QTest::qWaitForWindowExposed(studio.get()));
        auto* balance = child<QLabel>(QStringLiteral("studio-balance"));
        QTRY_COMPARE(balance->text(), QStringLiteral("PixelLab: 12 gerações"));
        QVERIFY(!balance->isHidden());
        QSignalSpy key(studio.get(), &AnimationStudio::keyRequested);
        child<QPushButton>(QStringLiteral("studio-key"))->click();
        QCOMPARE(key.size(), 1);
    }

    void translatesPromptLive()
    {
        auto* prompt = child<QLineEdit>(QStringLiteral("studio-prompt"));
        QCOMPARE(prompt->placeholderText(), QStringLiteral("Ex.: lançando uma bola de fogo"));
        QTest::keyClicks(prompt, QStringLiteral("pula e gira no ar"));
        QCOMPARE(child<QLineEdit>(QStringLiteral("studio-english"))->text(), QStringLiteral("jumps and spins in the air"));
        QVERIFY(child<QLabel>(QStringLiteral("studio-unknown"))->isHidden());
    }

    void unknownWordsWarned()
    {
        auto* prompt = child<QLineEdit>(QStringLiteral("studio-prompt"));
        auto* unknown = child<QLabel>(QStringLiteral("studio-unknown"));
        prompt->setText(QStringLiteral("dançando xablau"));
        QVERIFY(!unknown->isHidden());
        QCOMPARE(unknown->text(), QStringLiteral("Não sei traduzir: xablau — confira o inglês"));
        prompt->setText(QStringLiteral("andando"));
        QVERIFY(unknown->isHidden());
    }

    void noKeyDisablesAi()
    {
        keys->forget();
        auto* gen = child<QPushButton>(QStringLiteral("studio-generate-ai"));
        child<QToolButton>(QStringLiteral("studio-action-andar"))->click();
        QVERIFY(!gen->isEnabled());
        QVERIFY(child<QLabel>(QStringLiteral("studio-ai-reason"))->text().contains(QStringLiteral("Preferências › IA")));
        QVERIFY(child<QLabel>(QStringLiteral("studio-balance"))->isHidden());
    }

    void reasonsWhenNoActionOrEmptyFrame()
    {
        auto* gen = child<QPushButton>(QStringLiteral("studio-generate-ai"));
        QVERIFY(!gen->isEnabled()); // nenhuma ação ainda
        QVERIFY(!child<QLabel>(QStringLiteral("studio-ai-reason"))->text().isEmpty());
        auto sp = Sprite::create(40, 40);
        Document empty(std::move(sp));
        studio->setDocument(&empty);
        child<QToolButton>(QStringLiteral("studio-action-andar"))->click();
        QVERIFY(!gen->isEnabled());
        QVERIFY(child<QLabel>(QStringLiteral("studio-ai-reason"))->text().contains(QStringLiteral("vazio")));
        studio->setDocument(doc.get());
    }

    void chipsAreExclusiveAndUncheckable()
    {
        auto* andar = child<QToolButton>(QStringLiteral("studio-action-andar"));
        auto* correr = child<QToolButton>(QStringLiteral("studio-action-correr"));
        QCOMPARE(andar->text(), QStringLiteral("Andar"));
        QCOMPARE(child<QToolButton>(QStringLiteral("studio-action-dano"))->text(), QStringLiteral("Levar dano"));
        andar->click();
        correr->click();
        QVERIFY(!andar->isChecked());
        QVERIFY(correr->isChecked());
        correr->click();
        QVERIFY(!correr->isChecked());
    }

    void chipUsedWhenTextEmpty()
    {
        studio->show();
        QVERIFY(QTest::qWaitForWindowExposed(studio.get()));
        QTRY_COMPARE(child<QLabel>(QStringLiteral("studio-balance"))->text(), QStringLiteral("PixelLab: 12 gerações"));
        generateWalk();
        QCOMPARE(confirms, 1);
        QVERIFY2(lastCostText.contains(QStringLiteral("walking")), qPrintable(lastCostText));
        QVERIFY2(lastCostText.contains(QStringLiteral("Saldo: 12 gerações")), qPrintable(lastCostText));
        const QJsonObject body = lastPostBody();
        QCOMPARE(body.value("action").toString(), QStringLiteral("walking"));
        QCOMPARE(body.value("frame_count").toInt(), 8);
        QCOMPARE(studio->takes()[0].name, QStringLiteral("andar"));
    }

    void englishFieldWinsOverChip()
    {
        serveJob({{200, completed()}});
        child<QToolButton>(QStringLiteral("studio-action-andar"))->click();
        child<QLineEdit>(QStringLiteral("studio-prompt"))->setText(QStringLiteral("lançando uma bola de fogo"));
        child<QLineEdit>(QStringLiteral("studio-english"))->setText(QStringLiteral("casting a big fireball"));
        child<QPushButton>(QStringLiteral("studio-generate-ai"))->click();
        QTRY_COMPARE(int(studio->takes().size()), 1);
        QCOMPARE(lastPostBody().value("action").toString(), QStringLiteral("casting a big fireball"));
        QCOMPARE(studio->takes()[0].name, QStringLiteral("lançando uma bola"));
    }

    void generatesTakeFromServer()
    {
        generateWalk();
        const StudioTake& take = studio->takes()[0];
        QCOMPARE(int(take.frames.size()), 2);
        QCOMPARE(take.charged, std::optional<double>(1));
        QCOMPARE(take.frameMs, 100);
        const QRect crop = aiCropRect(studioBaseImage(doc->sprite(), 0));
        const QPoint at = crop.topLeft() + QPoint((crop.width() - 20) / 2, (crop.height() - 20) / 2);
        for (const QImage& f : take.frames) {
            QCOMPARE(f.size(), QSize(40, 40));
            QCOMPARE(f.pixel(at), qRgba(255, 0, 0, 255)); // preso à paleta
            QCOMPARE(qAlpha(f.pixel(at + QPoint(1, 1))), 0);
        }
        // O que foi enviado é o recorte do quadro base.
        const QJsonObject ff = lastPostBody().value("first_frame").toObject();
        QImage sent;
        QVERIFY(sent.loadFromData(QByteArray::fromBase64(ff.value("base64").toString().toLatin1()), "PNG"));
        QCOMPARE(sent.size(), crop.size());
        auto* list = child<QListWidget>(QStringLiteral("studio-takes"));
        QCOMPARE(list->count(), 1);
        QCOMPARE(list->currentRow(), 0);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("2q")));
        QVERIFY(studio->hasPendingWork());
        QVERIFY(child<QPushButton>(QStringLiteral("studio-regenerate"))->isEnabled());
    }

    void declinedCostSendsNothing()
    {
        accept = false;
        serveJob({{200, completed()}});
        child<QToolButton>(QStringLiteral("studio-action-correr"))->click();
        child<QPushButton>(QStringLiteral("studio-generate-ai"))->click();
        QCOMPARE(confirms, 1);
        QTest::qWait(100);
        QCOMPARE(server->count(QStringLiteral("POST /v2/animate-with-text-v3")), 0);
        QVERIFY(studio->takes().empty());
        QVERIFY(!studio->hasPendingWork());
    }

    void addToProject()
    {
        generateWalk();
        QSignalSpy added(studio.get(), &AnimationStudio::framesAdded);
        child<QPushButton>(QStringLiteral("studio-add"))->click();
        QCOMPARE(added.size(), 1);
        QCOMPARE(added.first().first().toInt(), 1);
        QCOMPARE(doc->sprite().frameCount(), 3);
        QCOMPARE(int(doc->sprite().tags().size()), 1);
        QCOMPARE(doc->sprite().tags()[0].name, QStringLiteral("andar"));
        QVERIFY(studio->takes().empty());
        QVERIFY(!studio->hasPendingWork());
    }

    void deleteTake()
    {
        generateWalk();
        child<QPushButton>(QStringLiteral("studio-delete"))->click();
        QVERIFY(studio->takes().empty());
        QCOMPARE(child<QListWidget>(QStringLiteral("studio-takes"))->count(), 0);
    }

    void regenerateRepeatsRequest()
    {
        generateWalk();
        child<QPushButton>(QStringLiteral("studio-regenerate"))->click();
        QTRY_COMPARE(int(studio->takes().size()), 2);
        QCOMPARE(confirms, 2);
        QCOMPARE(server->count(QStringLiteral("POST /v2/animate-with-text-v3")), 2);
        QCOMPARE(lastPostBody().value("action").toString(), QStringLiteral("walking"));
    }

    void resultAfterDocumentSwitchIgnored()
    {
        serveJob({{200, kProcessing}, {200, kProcessing}, {200, completed()}});
        child<QToolButton>(QStringLiteral("studio-action-andar"))->click();
        child<QPushButton>(QStringLiteral("studio-generate-ai"))->click();
        QTRY_VERIFY(server->count(QStringLiteral("POST /v2/animate-with-text-v3")) == 1);
        QVERIFY(studio->hasPendingWork());
        auto other = makeDocument();
        studio->setDocument(other.get());
        QTest::qWait(200);
        QVERIFY(studio->takes().empty());
        QVERIFY(!studio->hasPendingWork());
        QCOMPARE(other->sprite().frameCount(), 1);
        studio->setDocument(doc.get());
    }

    void framesFollowModel()
    {
        auto* frames = child<QSpinBox>(QStringLiteral("studio-frames"));
        auto* model = child<QComboBox>(QStringLiteral("studio-model"));
        QCOMPARE(frames->value(), 8);
        QCOMPARE(frames->singleStep(), 2);
        QCOMPARE(model->itemText(0), QStringLiteral("v3 (mais rápido)"));
        QCOMPARE(model->itemText(1), QStringLiteral("PixMiniMax"));
        model->setCurrentIndex(1);
        QCOMPARE(frames->value(), 8);
        QCOMPARE(frames->singleStep(), 4);
        QCOMPARE(frames->maximum(), 40);
        model->setCurrentIndex(0);
        frames->setValue(10);
        model->setCurrentIndex(1);
        QCOMPARE(frames->value(), 12);
        frames->setValue(40);
        model->setCurrentIndex(0);
        QCOMPARE(frames->value(), 16);
    }

    void generateButtonShowsCost()
    {
        auto* gen = child<QPushButton>(QStringLiteral("studio-generate-ai"));
        child<QToolButton>(QStringLiteral("studio-action-andar"))->click();
        QCOMPARE(gen->text(), QStringLiteral("Gerar com IA"));
        child<QComboBox>(QStringLiteral("studio-model"))->setCurrentIndex(1);
        QCOMPARE(gen->text(), QStringLiteral("Gerar com IA — ≈ 1 geração"));
    }

    void cancelStopsProgress()
    {
        serveJob({{200, kProcessing}});
        child<QToolButton>(QStringLiteral("studio-action-pular"))->click();
        child<QPushButton>(QStringLiteral("studio-generate-ai"))->click();
        auto* progress = child<QLabel>(QStringLiteral("studio-progress"));
        QTRY_VERIFY(server->count(QStringLiteral("GET /v2/background-jobs/j1")) >= 1);
        QVERIFY(progress->isVisibleTo(studio.get()));
        QVERIFY(progress->text().startsWith(QStringLiteral("Gerando… 0:0")));
        QVERIFY(!child<QPushButton>(QStringLiteral("studio-generate-ai"))->isEnabled());
        child<QPushButton>(QStringLiteral("studio-cancel"))->click();
        QVERIFY(!progress->isVisibleTo(studio.get()));
        QVERIFY(!studio->hasPendingWork());
        QTRY_COMPARE(server->count(QStringLiteral("DELETE /v2/background-jobs/j1")), 1);
        QVERIFY(errors.isEmpty());
    }

    void saveSample()
    {
        const QString dir = qEnvironmentVariable("ARTLAB_SCREENSHOT_DIR");
        if (dir.isEmpty())
            QSKIP("defina ARTLAB_SCREENSHOT_DIR=<pasta> para gravar a captura");
        QTemporaryDir userDir;
        ThemeManager themes(nullptr, userDir.path());
        for (const char* id : {"cripta", "grimorio"}) {
            themes.setTheme(QLatin1String(id));
            generateWalk();
            child<QLineEdit>(QStringLiteral("studio-prompt"))->setText(QStringLiteral("lançando uma bola de fogo xablau"));
            studio->resize(1100, 680);
            studio->show();
            QVERIFY(QTest::qWaitForWindowExposed(studio.get()));
            QTest::qWait(50);
            QVERIFY(studio->grab().save(dir + QStringLiteral("/estudio-%1.png").arg(QLatin1String(id))));
            child<QPushButton>(QStringLiteral("studio-delete"))->click();
        }
    }

    void serverErrorShown()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{402, R"({"detail":"no credits"})"}});
        child<QToolButton>(QStringLiteral("studio-action-pular"))->click();
        child<QPushButton>(QStringLiteral("studio-generate-ai"))->click();
        QTRY_COMPARE(errors.size(), 1);
        QCOMPARE(errors.first(), pixelLabHttpError(402, {}));
        QVERIFY(!studio->hasPendingWork());
    }
};

QTEST_MAIN(TstAnimationStudio)
#include "tst_animationstudio.moc"
