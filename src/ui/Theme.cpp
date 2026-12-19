#include "Theme.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("Theme", text);
}

bool fail(QString* error, const QString& message)
{
    if (error)
        *error = message;
    return false;
}

const QRegularExpression& variablePattern()
{
    static const QRegularExpression re(QStringLiteral("@\\{([A-Za-z0-9_-]+)\\}"));
    return re;
}

QHash<QString, QString> styleVariables(const Theme& t)
{
    QHash<QString, QString> v;
    for (auto it = t.colors.cbegin(); it != t.colors.cend(); ++it)
        v.insert(it.key(), it.value().name(QColor::HexRgb));
    v.insert(QStringLiteral("dir"), t.dir);
    v.insert(QStringLiteral("headFont"), QLatin1Char('"') + t.headFont + QLatin1Char('"'));
    v.insert(QStringLiteral("textFont"), QLatin1Char('"') + t.textFont + QLatin1Char('"'));
    v.insert(QStringLiteral("headSize"), QString::number(t.headSize));
    v.insert(QStringLiteral("textSize"), QString::number(t.textSize));
    v.insert(QStringLiteral("panelSlice"), QString::number(t.panelSlice));
    v.insert(QStringLiteral("titleSlice"), QString::number(t.titleSlice));
    return v;
}

QStringList requiredImages()
{
    QStringList files{QStringLiteral("backdrop.png"), QStringLiteral("panel.png"), QStringLiteral("title.png"),
                      QStringLiteral("button.png"), QStringLiteral("skull.png")};
    for (const QString& key : toolIconKeys())
        files << QStringLiteral("icons/%1.png").arg(key);
    return files;
}

} // namespace

QString effectsLevelKey(EffectsLevel level)
{
    switch (level) {
    case EffectsLevel::Off:
        return QStringLiteral("desligados");
    case EffectsLevel::Reduced:
        return QStringLiteral("reduzidos");
    case EffectsLevel::Full:
        break;
    }
    return QStringLiteral("completos");
}

std::optional<EffectsLevel> effectsLevelFromKey(const QString& key)
{
    for (EffectsLevel l : {EffectsLevel::Off, EffectsLevel::Reduced, EffectsLevel::Full})
        if (effectsLevelKey(l) == key)
            return l;
    return std::nullopt;
}

QColor Theme::color(const QString& key) const
{
    return colors.value(key, QColor(0xff, 0x00, 0xff));
}

QString Theme::path(const QString& file) const
{
    return dir + QLatin1Char('/') + file;
}

const QStringList& requiredColorKeys()
{
    static const QStringList keys{QStringLiteral("bg"),   QStringLiteral("menu"),   QStringLiteral("panel"),
                                  QStringLiteral("panel2"), QStringLiteral("line"), QStringLiteral("edge"),
                                  QStringLiteral("hi"),   QStringLiteral("text"),   QStringLiteral("muted"),
                                  QStringLiteral("accent"), QStringLiteral("accent2")};
    return keys;
}

const QStringList& toolIconKeys()
{
    static const QStringList keys{QStringLiteral("pencil"),    QStringLiteral("eraser"),  QStringLiteral("bucket"),
                                  QStringLiteral("line"),      QStringLiteral("rectangle"), QStringLiteral("ellipse"),
                                  QStringLiteral("select"),    QStringLiteral("move"),    QStringLiteral("eyedropper"),
                                  QStringLiteral("wand"),      QStringLiteral("lasso"),   QStringLiteral("gradient")};
    return keys;
}

std::optional<Theme> loadTheme(const QString& folder, QString* error)
{
    Theme t;
    t.dir = QDir::fromNativeSeparators(folder);
    while (t.dir.size() > 1 && t.dir.endsWith(QLatin1Char('/')))
        t.dir.chop(1);

    QFile file(t.path(QStringLiteral("theme.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        fail(error, tr("Não foi possível ler \"%1\".").arg(file.fileName()));
        return std::nullopt;
    }
    QJsonParseError parse;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        fail(error, tr("theme.json inválido: %1")
                        .arg(parse.error != QJsonParseError::NoError ? parse.errorString() : tr("não é um objeto")));
        return std::nullopt;
    }
    const QJsonObject o = doc.object();
    const int format = o.value(QStringLiteral("format")).toInt(0);
    if (format != 1) {
        fail(error, tr("Formato de tema não suportado (%1).").arg(format));
        return std::nullopt;
    }
    for (const char* field : {"id", "name"}) {
        if (o.value(QLatin1String(field)).toString().trimmed().isEmpty()) {
            fail(error, tr("Falta o campo \"%1\".").arg(QLatin1String(field)));
            return std::nullopt;
        }
    }
    t.id = o.value(QStringLiteral("id")).toString();
    static const QRegularExpression idPattern(QStringLiteral("^[a-z0-9-]+$"));
    if (!idPattern.match(t.id).hasMatch()) {
        fail(error, tr("Identificador de tema inválido."));
        return std::nullopt;
    }
    t.name = o.value(QStringLiteral("name")).toString().trimmed();
    t.description = o.value(QStringLiteral("description")).toString().trimmed();

    const QJsonObject colors = o.value(QStringLiteral("colors")).toObject();
    for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
        const QColor c = QColor::fromString(it.value().toString());
        if (!c.isValid()) {
            fail(error, tr("Cor inválida em \"%1\".").arg(it.key()));
            return std::nullopt;
        }
        t.colors.insert(it.key(), c);
    }
    for (const QString& key : requiredColorKeys()) {
        if (!t.colors.contains(key)) {
            fail(error, tr("Falta a cor \"%1\".").arg(key));
            return std::nullopt;
        }
    }

    const QJsonObject fonts = o.value(QStringLiteral("fonts")).toObject();
    t.headFont = fonts.value(QStringLiteral("head")).toString(QStringLiteral("Pixelify Sans"));
    t.textFont = fonts.value(QStringLiteral("text")).toString(QStringLiteral("Pixelify Sans"));
    t.headSize = std::clamp(fonts.value(QStringLiteral("headSize")).toInt(t.headSize), 8, 72);
    t.textSize = std::clamp(fonts.value(QStringLiteral("textSize")).toInt(t.textSize), 8, 72);
    t.panelSlice = std::clamp(o.value(QStringLiteral("panelSlice")).toInt(t.panelSlice), 0, 64);
    t.titleSlice = std::clamp(o.value(QStringLiteral("titleSlice")).toInt(t.titleSlice), 0, 64);
    t.titleIcon = o.value(QStringLiteral("titleIcon")).toBool(false);
    const QString initial = o.value(QStringLiteral("titleInitial")).toString();
    if (!initial.isEmpty()) {
        t.titleInitial = QColor::fromString(initial);
        if (!t.titleInitial.isValid()) {
            fail(error, tr("Cor inválida em \"%1\".").arg(QStringLiteral("titleInitial")));
            return std::nullopt;
        }
    }

    const QJsonArray effects = o.value(QStringLiteral("effects")).toArray();
    for (const QJsonValue& v : effects) {
        QJsonObject params = v.toObject();
        const QString type = params.take(QStringLiteral("type")).toString();
        if (!type.isEmpty())
            t.effects.append(EffectSpec{type, params});
    }

    for (const QString& image : requiredImages()) {
        const QImage img(t.path(image));
        if (img.isNull()) {
            fail(error, tr("Falta a imagem \"%1\".").arg(image));
            return std::nullopt;
        }
        if (image == QLatin1String("backdrop.png"))
            t.backdrop = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    QFile qss(t.path(QStringLiteral("style.qss")));
    if (!qss.open(QIODevice::ReadOnly)) {
        fail(error, tr("Não foi possível ler \"%1\".").arg(qss.fileName()));
        return std::nullopt;
    }
    t.styleSheetTemplate = QString::fromUtf8(qss.readAll());
    const QHash<QString, QString> vars = styleVariables(t);
    auto matches = variablePattern().globalMatch(t.styleSheetTemplate);
    while (matches.hasNext()) {
        const QString name = matches.next().captured(1);
        if (!vars.contains(name)) {
            fail(error, tr("Variável desconhecida @{%1} em style.qss.").arg(name));
            return std::nullopt;
        }
    }
    return t;
}

QString renderStyleSheet(const Theme& theme)
{
    const QHash<QString, QString> vars = styleVariables(theme);
    QString out;
    out.reserve(theme.styleSheetTemplate.size() + 1024);
    qsizetype last = 0;
    auto matches = variablePattern().globalMatch(theme.styleSheetTemplate);
    while (matches.hasNext()) {
        const QRegularExpressionMatch m = matches.next();
        out += QStringView(theme.styleSheetTemplate).mid(last, m.capturedStart() - last);
        out += vars.value(m.captured(1), m.captured(0));
        last = m.capturedEnd();
    }
    out += QStringView(theme.styleSheetTemplate).mid(last);
    return out;
}

QPalette themePalette(const Theme& t)
{
    QPalette p;
    auto set = [&](QPalette::ColorRole role, const char* key) {
        p.setColor(QPalette::All, role, t.color(QLatin1String(key)));
    };
    set(QPalette::Window, "panel");
    set(QPalette::WindowText, "text");
    set(QPalette::Base, "panel2");
    set(QPalette::AlternateBase, "menu");
    set(QPalette::Text, "text");
    set(QPalette::Button, "panel");
    set(QPalette::ButtonText, "text");
    set(QPalette::Highlight, "accent");
    set(QPalette::HighlightedText, "bg");
    set(QPalette::BrightText, "accent2");
    set(QPalette::Link, "accent2");
    set(QPalette::PlaceholderText, "muted");
    set(QPalette::ToolTipBase, "menu");
    set(QPalette::ToolTipText, "text");
    set(QPalette::Light, "hi");
    set(QPalette::Midlight, "hi");
    set(QPalette::Mid, "edge");
    set(QPalette::Dark, "edge");
    set(QPalette::Shadow, "line");
    for (QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, t.color(QStringLiteral("muted")));
    return p;
}
