#include "Lospec.h"

#include "PaletteOps.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("Lospec", text);
}

void setError(QString* error, const QString& message)
{
    if (error)
        *error = message;
}

} // namespace

QString lospecSlug(const QString& input)
{
    QString s = input.trimmed().toLower();
    const qsizetype marker = s.indexOf(QStringLiteral("palette-list/"));
    if (marker >= 0)
        s = s.mid(marker + int(qstrlen("palette-list/")));
    while (s.endsWith(QLatin1Char('/')))
        s.chop(1);
    for (const char* suffix : {".json", ".hex"})
        if (s.endsWith(QLatin1String(suffix)))
            s.chop(qsizetype(qstrlen(suffix)));
    static const QRegularExpression valid(QStringLiteral("^[a-z0-9]+(-[a-z0-9]+)*$"));
    return valid.match(s).hasMatch() ? s : QString();
}

QUrl lospecUrl(const QString& slug, const QUrl& base)
{
    return base.resolved(QUrl(slug + QStringLiteral(".json")));
}

std::optional<LospecPalette> parseLospecJson(const QByteArray& json, QString* error)
{
    const QString bad = tr("O Lospec mandou uma paleta que o ArtLab não entendeu.");
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    const QJsonArray colors = doc.object().value(QStringLiteral("colors")).toArray();
    if (!doc.isObject() || colors.isEmpty()) {
        setError(error, bad);
        return std::nullopt;
    }
    if (colors.size() > kMaxPaletteColors) {
        setError(error, QCoreApplication::translate("PaletteFiles", "A paleta tem mais de %1 cores.").arg(kMaxPaletteColors));
        return std::nullopt;
    }
    static const QRegularExpression hex(QStringLiteral("^#?([0-9a-fA-F]{6})$"));
    LospecPalette palette;
    palette.name = doc.object().value(QStringLiteral("name")).toString();
    for (const QJsonValue& v : colors) {
        const QRegularExpressionMatch m = hex.match(v.toString());
        if (!m.hasMatch()) {
            setError(error, bad);
            return std::nullopt;
        }
        palette.colors.append(0xff000000u | m.captured(1).toUInt(nullptr, 16));
    }
    return palette;
}
