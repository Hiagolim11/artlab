#include "FileIO.h"

#include <QFileInfo>
#include <QSaveFile>

QString displayFileName(const QString& path)
{
    return QFileInfo(path).fileName();
}

bool writeFileBytes(const QString& path, const QByteArray& bytes)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}
