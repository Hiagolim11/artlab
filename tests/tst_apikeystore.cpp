#include <QtTest>

#include "ApiKeyStore.h"

namespace {

// Cofre de mentira: responde na hora, com "ok" configurável, e guarda o que recebeu.
struct FakeBackend : ApiKeyStore::Backend
{
    bool ok = true;
    QString stored;
    QStringList calls;

    void read(std::function<void(bool, const QString&)> done) override
    {
        calls << QStringLiteral("read");
        done(ok, ok ? stored : QString());
    }
    void write(const QString& key, std::function<void(bool)> done) override
    {
        calls << QStringLiteral("write:") + key;
        if (ok)
            stored = key;
        done(ok);
    }
    void remove(std::function<void(bool)> done) override
    {
        calls << QStringLiteral("remove");
        if (ok)
            stored.clear();
        done(ok);
    }
};

} // namespace

class TstApiKeyStore : public QObject
{
    Q_OBJECT

private slots:
    void trimsPastedKey()
    {
        auto backend = std::make_unique<FakeBackend>();
        FakeBackend* fake = backend.get();
        ApiKeyStore store(std::move(backend));
        store.setKey(QStringLiteral("  pl-abc\n"));
        QCOMPARE(store.key(), QStringLiteral("pl-abc"));
        QCOMPARE(fake->stored, QStringLiteral("pl-abc"));
        QVERIFY(store.persistent());
    }

    void loadReadsBackend()
    {
        auto backend = std::make_unique<FakeBackend>();
        backend->stored = QStringLiteral("pl-xyz");
        ApiKeyStore store(std::move(backend));
        QSignalSpy changed(&store, &ApiKeyStore::changed);
        QVERIFY(!store.hasKey());
        store.load();
        QVERIFY(store.hasKey());
        QCOMPARE(store.key(), QStringLiteral("pl-xyz"));
        QVERIFY(store.persistent());
        QCOMPARE(changed.size(), 1);
    }

    void unavailableKeepsInMemory()
    {
        auto backend = std::make_unique<FakeBackend>();
        backend->ok = false;
        ApiKeyStore store(std::move(backend));
        store.load();
        QVERIFY(!store.persistent());
        store.setKey(QStringLiteral("k"));
        QCOMPARE(store.key(), QStringLiteral("k"));
        QVERIFY(store.hasKey());
        QVERIFY(!store.persistent());
    }

    void forgetClearsBoth()
    {
        auto backend = std::make_unique<FakeBackend>();
        FakeBackend* fake = backend.get();
        ApiKeyStore store(std::move(backend));
        store.setKey(QStringLiteral("pl-1"));
        QSignalSpy changed(&store, &ApiKeyStore::changed);
        store.forget();
        QVERIFY(!store.hasKey());
        QVERIFY(fake->stored.isEmpty());
        QVERIFY(fake->calls.contains(QStringLiteral("remove")));
        QCOMPARE(changed.size(), 1);
    }

    void emptyKeyForgets()
    {
        auto backend = std::make_unique<FakeBackend>();
        FakeBackend* fake = backend.get();
        ApiKeyStore store(std::move(backend));
        store.setKey(QStringLiteral("pl-1"));
        store.setKey(QStringLiteral("   "));
        QVERIFY(!store.hasKey());
        QCOMPARE(fake->calls.last(), QStringLiteral("remove"));
    }

    void memoryBackendRoundTrip()
    {
        ApiKeyStore a(ApiKeyStore::memoryBackend());
        a.setKey(QStringLiteral("pl-mem"));
        ApiKeyStore b(ApiKeyStore::memoryBackend());
        b.load();
        QCOMPARE(b.key(), QStringLiteral("pl-mem"));
        QVERIFY(b.persistent());
        b.forget();
        ApiKeyStore c(ApiKeyStore::memoryBackend());
        c.load();
        QVERIFY(!c.hasKey());
    }
};

QTEST_GUILESS_MAIN(TstApiKeyStore)
#include "tst_apikeystore.moc"
