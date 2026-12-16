#include "Recovery.h"

#include "Export.h"
#include "PxaFormat.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

namespace {

QString filePath(const QString& dir, const QString& id, const char* suffix)
{
    return dir + QLatin1Char('/') + id + QLatin1String(suffix);
}

// Trava que só é considerada abandonada quando o processo dono morreu (nunca pela idade:
// uma janela aberta há horas continua viva).
std::unique_ptr<QLockFile> makeLock(const QString& path)
{
    auto lock = std::make_unique<QLockFile>(path);
    lock->setStaleLockTime(0);
    return lock;
}

} // namespace

RecoverySession::RecoverySession(const QString& dir)
    : dir_(dir)
    , id_(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    if (!QDir().mkpath(dir_) || !QFileInfo(dir_).isDir())
        return;
    auto lock = makeLock(path(".lock"));
    if (lock->tryLock(0))
        lock_ = std::move(lock);
}

RecoverySession::~RecoverySession()
{
    if (!lock_)
        return;
    clear();
    lock_->unlock(); // apaga o .lock
}

bool RecoverySession::isActive() const
{
    return lock_ != nullptr;
}

QString RecoverySession::path(const QString& suffix) const
{
    return filePath(dir_, id_, suffix.toLatin1().constData());
}

bool RecoverySession::save(const Sprite& sprite, const QString& originalPath, const QString& name, QString* error)
{
    if (!isActive()) {
        if (error)
            *error = QCoreApplication::translate("Recovery", "A pasta de recuperação não está disponível.");
        return false;
    }
    if (!savePxa(sprite, path(".pxa"), error))
        return false;
    const QJsonObject info{{QStringLiteral("version"), 1},
                           {QStringLiteral("original"), originalPath},
                           {QStringLiteral("name"), name},
                           {QStringLiteral("saved"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
    return writeFileSafely(path(".json"), QJsonDocument(info).toJson(), error);
}

void RecoverySession::clear()
{
    QFile::remove(path(".pxa"));
    QFile::remove(path(".json"));
}

bool RecoverySession::hasSnapshot() const
{
    return isActive() && QFile::exists(path(".pxa")) && QFile::exists(path(".json"));
}

QString RecoverySession::defaultDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/recuperacao");
}

QList<RecoveryEntry> RecoverySession::orphans(const QString& dir)
{
    QList<RecoveryEntry> list;
    const QFileInfoList infos = QDir(dir).entryInfoList({QStringLiteral("*.json")}, QDir::Files);
    for (const QFileInfo& fi : infos) {
        const QString id = fi.completeBaseName();
        auto lock = makeLock(filePath(dir, id, ".lock"));
        if (!lock->tryLock(0))
            continue; // sessão viva (outra janela ou este processo)
        lock->unlock();

        RecoveryEntry entry{id, filePath(dir, id, ".pxa"), QString(), id, QDateTime()};
        QFile file(fi.filePath());
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonObject o = QJsonDocument::fromJson(file.read(64 * 1024)).object();
            if (o.value(QStringLiteral("version")).toInt() == 1) {
                entry.originalPath = o.value(QStringLiteral("original")).toString();
                const QString name = o.value(QStringLiteral("name")).toString();
                if (!name.isEmpty())
                    entry.name = name;
                entry.savedAt = QDateTime::fromString(o.value(QStringLiteral("saved")).toString(), Qt::ISODate);
            }
        }
        list.append(entry);
    }
    // Mais recente primeiro; ilegíveis (data inválida) no fim.
    std::stable_sort(list.begin(), list.end(), [](const RecoveryEntry& a, const RecoveryEntry& b) {
        if (a.savedAt.isValid() != b.savedAt.isValid())
            return a.savedAt.isValid();
        return a.savedAt > b.savedAt;
    });
    return list;
}

void RecoverySession::discard(const QString& dir, const QString& id)
{
    QFile::remove(filePath(dir, id, ".pxa"));
    QFile::remove(filePath(dir, id, ".json"));
    QFile::remove(filePath(dir, id, ".lock"));
}
