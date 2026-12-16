#include "PaletteFiles.h"

#include "Export.h"
#include "PaletteOps.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("PaletteFiles", text);
}

void setError(QString* error, const QString& message)
{
    if (error)
        *error = message;
}

enum class Kind { Unknown, Gpl, Hex };

Kind kindOf(const QString& path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == QLatin1String("gpl") ? Kind::Gpl : ext == QLatin1String("hex") ? Kind::Hex : Kind::Unknown;
}

QString unknownKind()
{
    return tr("Formato de paleta desconhecido: use .gpl ou .hex.");
}

QString badLine(int line)
{
    return tr("Linha %1 da paleta é inválida.").arg(line);
}

bool parseGpl(const QStringList& lines, QList<QRgb>* colors, QString* error)
{
    if (lines.isEmpty() || lines.first().trimmed() != QLatin1String("GIMP Palette")) {
        setError(error, tr("O arquivo não é uma paleta do GIMP."));
        return false;
    }
    static const QRegularExpression spaces(QStringLiteral("\\s+"));
    for (qsizetype i = 1; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1String("Name:"))
            || line.startsWith(QLatin1String("Columns:")))
            continue;
        const QStringList parts = line.split(spaces, Qt::SkipEmptyParts);
        int rgb[3];
        bool ok = parts.size() >= 3;
        for (int c = 0; ok && c < 3; ++c) {
            rgb[c] = parts.at(c).toInt(&ok);
            ok = ok && rgb[c] >= 0 && rgb[c] <= 255;
        }
        if (!ok) {
            setError(error, badLine(int(i) + 1));
            return false;
        }
        colors->append(qRgb(rgb[0], rgb[1], rgb[2]));
    }
    return true;
}

bool parseHex(const QStringList& lines, QList<QRgb>* colors, QString* error)
{
    static const QRegularExpression hex(QStringLiteral("^#?([0-9a-fA-F]{6})$"));
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty())
            continue;
        const QRegularExpressionMatch m = hex.match(line);
        if (!m.hasMatch()) {
            setError(error, badLine(int(i) + 1));
            return false;
        }
        colors->append(0xff000000u | m.captured(1).toUInt(nullptr, 16));
    }
    return true;
}

} // namespace

QList<QRgb> loadPaletteFile(const QString& path, QString* error)
{
    const Kind kind = kindOf(path);
    if (kind == Kind::Unknown) {
        setError(error, unknownKind());
        return {};
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, tr("Não foi possível abrir \"%1\".").arg(QFileInfo(path).fileName()));
        return {};
    }
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    QList<QRgb> colors;
    if (!(kind == Kind::Gpl ? parseGpl(lines, &colors, error) : parseHex(lines, &colors, error)))
        return {};
    if (colors.isEmpty()) {
        setError(error, tr("A paleta não tem nenhuma cor."));
        return {};
    }
    if (colors.size() > kMaxPaletteColors) {
        setError(error, tr("A paleta tem mais de %1 cores.").arg(kMaxPaletteColors));
        return {};
    }
    return colors;
}

bool savePaletteFile(const QList<QRgb>& colors, const QString& path, QString* error)
{
    const Kind kind = kindOf(path);
    if (kind == Kind::Unknown) {
        setError(error, unknownKind());
        return false;
    }
    if (colors.size() > kMaxPaletteColors) {
        setError(error, tr("A paleta tem mais de %1 cores.").arg(kMaxPaletteColors));
        return false;
    }
    QByteArray out;
    if (kind == Kind::Gpl)
        out = "GIMP Palette\nName: ArtLab\nColumns: 16\n#\n";
    for (QRgb c : colors) {
        const QByteArray hex = QStringLiteral("%1").arg(c & 0xffffff, 6, 16, QLatin1Char('0')).toLatin1();
        if (kind == Kind::Gpl)
            out += QStringLiteral("%1 %2 %3\t#").arg(qRed(c), 3).arg(qGreen(c), 3).arg(qBlue(c), 3).toLatin1() + hex + '\n';
        else
            out += hex + '\n';
    }
    return writeFileSafely(path, out, error);
}
