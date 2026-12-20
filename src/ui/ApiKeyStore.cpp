#include "ApiKeyStore.h"

#include <qtkeychain/keychain.h>

namespace {

const QString kService = QStringLiteral("ArtLab");
const QString kAccount = QStringLiteral("pixellab-api-key");

class SystemBackend : public ApiKeyStore::Backend
{
public:
    void read(std::function<void(bool, const QString&)> done) override
    {
        auto* job = new QKeychain::ReadPasswordJob(kService);
        job->setAutoDelete(true);
        job->setKey(kAccount);
        QObject::connect(job, &QKeychain::Job::finished, job, [done = std::move(done)](QKeychain::Job* j) {
            auto* r = static_cast<QKeychain::ReadPasswordJob*>(j);
            if (r->error() == QKeychain::NoError)
                done(true, r->textData());
            else if (r->error() == QKeychain::EntryNotFound)
                done(true, QString());
            else
                done(false, QString());
        });
        job->start();
    }

    void write(const QString& key, std::function<void(bool)> done) override
    {
        auto* job = new QKeychain::WritePasswordJob(kService);
        job->setAutoDelete(true);
        job->setKey(kAccount);
        job->setTextData(key);
        QObject::connect(job, &QKeychain::Job::finished, job, [done = std::move(done)](QKeychain::Job* j) {
            done(j->error() == QKeychain::NoError);
        });
        job->start();
    }

    void remove(std::function<void(bool)> done) override
    {
        auto* job = new QKeychain::DeletePasswordJob(kService);
        job->setAutoDelete(true);
        job->setKey(kAccount);
        QObject::connect(job, &QKeychain::Job::finished, job, [done = std::move(done)](QKeychain::Job* j) {
            done(j->error() == QKeychain::NoError || j->error() == QKeychain::EntryNotFound);
        });
        job->start();
    }
};

QString& memoryKey()
{
    static QString key;
    return key;
}

class MemoryBackend : public ApiKeyStore::Backend
{
public:
    void read(std::function<void(bool, const QString&)> done) override { done(true, memoryKey()); }
    void write(const QString& key, std::function<void(bool)> done) override
    {
        memoryKey() = key;
        done(true);
    }
    void remove(std::function<void(bool)> done) override
    {
        memoryKey().clear();
        done(true);
    }
};

} // namespace

std::unique_ptr<ApiKeyStore::Backend> ApiKeyStore::systemBackend()
{
    return std::make_unique<SystemBackend>();
}

std::unique_ptr<ApiKeyStore::Backend> ApiKeyStore::memoryBackend()
{
    return std::make_unique<MemoryBackend>();
}

ApiKeyStore::ApiKeyStore(std::unique_ptr<Backend> backend, QObject* parent)
    : QObject(parent)
    , backend_(backend ? std::move(backend) : systemBackend())
    , alive_(std::make_shared<bool>(true))
{
}

ApiKeyStore::~ApiKeyStore()
{
    *alive_ = false;
}

void ApiKeyStore::load()
{
    std::weak_ptr<bool> alive = alive_;
    backend_->read([this, alive](bool ok, const QString& key) {
        if (alive.expired())
            return;
        persistent_ = ok;
        if (ok)
            key_ = key.trimmed();
        emit changed();
    });
}

void ApiKeyStore::setKey(const QString& key)
{
    QString clean = key;
    clean.remove(QLatin1Char('\n')).remove(QLatin1Char('\r'));
    clean = clean.trimmed();
    if (clean.isEmpty()) {
        forget();
        return;
    }
    key_ = clean;
    std::weak_ptr<bool> alive = alive_;
    backend_->write(clean, [this, alive](bool ok) {
        if (alive.expired())
            return;
        persistent_ = ok;
        emit changed();
    });
}

void ApiKeyStore::forget()
{
    key_.clear();
    std::weak_ptr<bool> alive = alive_;
    backend_->remove([this, alive](bool ok) {
        if (alive.expired())
            return;
        if (ok)
            persistent_ = true;
        emit changed();
    });
}
