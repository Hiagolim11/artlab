#include "FileIO.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUrl>

#include <algorithm>

bool isContentUri(const QString& path)
{
    return path.startsWith(QLatin1String("content:"));
}

QString displayFileName(const QString& path)
{
    if (!isContentUri(path))
        return QFileInfo(path).fileName();
#ifdef Q_OS_ANDROID
    // No Android o Qt pergunta ao provedor o nome de exibição (o do Drive não está na URI).
    const QString providerName = QFileInfo(path).fileName();
    if (!providerName.isEmpty() && !providerName.contains(QLatin1Char('%')) && !isContentUri(providerName))
        return providerName;
#endif
    QString segment = path;
    while (segment.endsWith(QLatin1Char('/')))
        segment.chop(1);
    segment = segment.mid(segment.lastIndexOf(QLatin1Char('/')) + 1);
    const QString decoded = QUrl::fromPercentEncoding(segment.toUtf8());
    const qsizetype cut = std::max(decoded.lastIndexOf(QLatin1Char('/')), decoded.lastIndexOf(QLatin1Char(':')));
    const QString name = decoded.mid(cut + 1);
    return name.isEmpty() ? decoded : name;
}

WriteMode writeModeFor(const QString& path)
{
    return isContentUri(path) ? WriteMode::Direct : WriteMode::Safe;
}

bool writeFileBytes(const QString& path, const QByteArray& bytes, WriteMode mode)
{
    if (mode == WriteMode::Safe) {
        QSaveFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
    }
    // Truncate: sem ele, gravar por cima de um arquivo maior deixaria o resto dos bytes antigos.
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool written = file.write(bytes) == bytes.size() && file.flush();
    file.close();
    return written && file.error() == QFileDevice::NoError;
}
