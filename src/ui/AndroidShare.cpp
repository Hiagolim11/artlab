#include "AndroidShare.h"

#include <QFileInfo>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

bool shareFileWithAndroid(const QString& path, const QString& mime)
{
    const auto context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return false;
    const QJniObject jPath = QJniObject::fromString(path);
    const QJniObject jMime = QJniObject::fromString(mime);
    const jboolean ok = QJniObject::callStaticMethod<jboolean>(
        "io/github/hiagolim11/artlab/ShareHelper", "share",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)Z", context.object(),
        jPath.object<jstring>(), jMime.object<jstring>());
    QJniEnvironment env;
    if (env.checkAndClearExceptions())
        return false;
    return ok;
}
#else
bool shareFileWithAndroid(const QString&, const QString&)
{
    return false;
}
#endif

QString shareMimeType(const QString& fileName)
{
    const QString suffix = QFileInfo(fileName).suffix().toLower();
    if (suffix == QLatin1String("png"))
        return QStringLiteral("image/png");
    if (suffix == QLatin1String("gif"))
        return QStringLiteral("image/gif");
    if (suffix == QLatin1String("zip"))
        return QStringLiteral("application/zip");
    return QStringLiteral("application/octet-stream");
}
