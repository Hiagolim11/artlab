#include "Theme.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

namespace {

// Copia um tema embutido para uma pasta editável.
QString copyTheme(const QString& id, const QTemporaryDir& tmp)
{
    const QString src = QStringLiteral(":/themes/") + id;
    const QString dst = tmp.path() + QLatin1Char('/') + id;
    QDirIterator it(src, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString file = it.next();
        const QString target = dst + file.mid(src.size());
        QDir().mkpath(QFileInfo(target).path());
        QFile::copy(file, target);
        QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner);
    }
    return dst;
}

QJsonObject readJson(const QString& dir)
{
    QFile f(dir + QStringLiteral("/theme.json"));
    f.open(QIODevice::ReadOnly);
    return QJsonDocument::fromJson(f.readAll()).object();
}

void writeJson(const QString& dir, const QJsonObject& o)
{
    QFile f(dir + QStringLiteral("/theme.json"));
    f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    f.write(QJsonDocument(o).toJson());
}

QStringList effectTypes(const Theme& t)
{
    QStringList out;
    for (const EffectSpec& e : t.effects)
        out << e.type;
    return out;
}

} // namespace

class TestTheme : public QObject
{
    Q_OBJECT
private slots:
    void builtInCriptaLoads()
    {
        QString error;
        const std::optional<Theme> t = loadTheme(QStringLiteral(":/themes/cripta"), &error);
        QVERIFY2(t, qPrintable(error));
        QCOMPARE(t->id, QStringLiteral("cripta"));
        QCOMPARE(t->name, QStringLiteral("Cripta de Pedra"));
        QCOMPARE(t->description, QStringLiteral("Pedra, tochas tremulando, brasas e correntes."));
        QCOMPARE(t->dir, QStringLiteral(":/themes/cripta"));
        QCOMPARE(t->color(QStringLiteral("accent")), QColor(QStringLiteral("#f2a43c")));
        QCOMPARE(t->color(QStringLiteral("bg")), QColor(QStringLiteral("#0e0c0b")));
        QCOMPARE(t->headFont, QStringLiteral("Jacquard 24"));
        QCOMPARE(t->headSize, 24);
        QCOMPARE(t->textFont, QStringLiteral("Pixelify Sans"));
        QCOMPARE(t->textSize, 15);
        QVERIFY(t->titleIcon);
        QVERIFY(!t->titleInitial.isValid());
        QCOMPARE(t->backdrop.size(), QSize(128, 64));
        QCOMPARE(effectTypes(*t), (QStringList{"moss", "cobweb", "chain", "chain", "torch", "torch", "embers"}));
        QCOMPARE(t->effects.at(2).params.value(QStringLiteral("x")).toDouble(), 0.12);
        QCOMPARE(t->path(QStringLiteral("panel.png")), QStringLiteral(":/themes/cripta/panel.png"));
        QCOMPARE(t->color(QStringLiteral("nada")), QColor(QStringLiteral("#ff00ff")));
    }

    void builtInGrimorioLoads()
    {
        QString error;
        const std::optional<Theme> t = loadTheme(QStringLiteral(":/themes/grimorio"), &error);
        QVERIFY2(t, qPrintable(error));
        QCOMPARE(t->name, QStringLiteral("Grimório Sangrento"));
        QCOMPARE(t->description, QStringLiteral("Couro, ouro, velas, runas e sangue escorrendo."));
        QCOMPARE(t->color(QStringLiteral("accent")), QColor(QStringLiteral("#e0434f")));
        QCOMPARE(t->color(QStringLiteral("line")), QColor(QStringLiteral("#8a6a2c")));
        QCOMPARE(t->headFont, QStringLiteral("Jacquarda Bastarda 9"));
        QCOMPARE(t->headSize, 18);
        QVERIFY(!t->titleIcon);
        QCOMPARE(t->titleInitial, QColor(QStringLiteral("#e0434f")));
        QCOMPARE(effectTypes(*t), (QStringList{"blood", "ribbon", "goldFrame", "runes", "candles", "candles"}));
    }

    void missingColorFails()
    {
        QTemporaryDir tmp;
        const QString dir = copyTheme(QStringLiteral("cripta"), tmp);
        QJsonObject o = readJson(dir);
        QJsonObject colors = o.value(QStringLiteral("colors")).toObject();
        colors.remove(QStringLiteral("accent"));
        o.insert(QStringLiteral("colors"), colors);
        writeJson(dir, o);
        QString error;
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Falta a cor \"accent\"."));
    }

    void invalidColorFails()
    {
        QTemporaryDir tmp;
        const QString dir = copyTheme(QStringLiteral("cripta"), tmp);
        QJsonObject o = readJson(dir);
        QJsonObject colors = o.value(QStringLiteral("colors")).toObject();
        colors.insert(QStringLiteral("accent"), QStringLiteral("azul"));
        o.insert(QStringLiteral("colors"), colors);
        writeJson(dir, o);
        QString error;
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Cor inválida em \"accent\"."));
    }

    void missingImageFails()
    {
        QTemporaryDir tmp;
        const QString dir = copyTheme(QStringLiteral("grimorio"), tmp);
        QVERIFY(QFile::remove(dir + QStringLiteral("/icons/pencil.png")));
        QString error;
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Falta a imagem \"icons/pencil.png\"."));
    }

    void badJsonFormatAndId()
    {
        QTemporaryDir tmp;
        const QString dir = copyTheme(QStringLiteral("cripta"), tmp);
        const QJsonObject good = readJson(dir);
        QString error;

        QFile f(dir + QStringLiteral("/theme.json"));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("{ \"format\": 1, ");
        f.close();
        QVERIFY(!loadTheme(dir, &error));
        QVERIFY2(error.startsWith(QStringLiteral("theme.json inválido")), qPrintable(error));

        QJsonObject o = good;
        o.insert(QStringLiteral("format"), 2);
        writeJson(dir, o);
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Formato de tema não suportado (2)."));

        o = good;
        o.insert(QStringLiteral("id"), QStringLiteral("Meu Tema"));
        writeJson(dir, o);
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Identificador de tema inválido."));

        o = good;
        o.remove(QStringLiteral("name"));
        writeJson(dir, o);
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Falta o campo \"name\"."));

        QVERIFY(QFile::remove(dir + QStringLiteral("/theme.json")));
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Não foi possível ler \"%1\".").arg(dir + QStringLiteral("/theme.json")));
    }

    void unknownVariableFails()
    {
        QTemporaryDir tmp;
        const QString dir = copyTheme(QStringLiteral("cripta"), tmp);
        QFile f(dir + QStringLiteral("/style.qss"));
        QVERIFY(f.open(QIODevice::Append));
        f.write("\nQLabel { color: @{nada}; }\n");
        f.close();
        QString error;
        QVERIFY(!loadTheme(dir, &error));
        QCOMPARE(error, QStringLiteral("Variável desconhecida @{nada} em style.qss."));
    }

    void styleSheetSubstitutes()
    {
        const std::optional<Theme> t = loadTheme(QStringLiteral(":/themes/cripta"), nullptr);
        QVERIFY(t);
        const QString qss = renderStyleSheet(*t);
        QVERIFY(qss.contains(QStringLiteral("#f2a43c")));
        QVERIFY(qss.contains(QStringLiteral(":/themes/cripta/panel.png")));
        QVERIFY(qss.contains(QStringLiteral("\"Jacquard 24\"")));
        QVERIFY(!qss.contains(QStringLiteral("@{")));
    }

    void styleSheetColorsAreColors()
    {
        for (const char* id : {"cripta", "grimorio"}) {
            const std::optional<Theme> t = loadTheme(QStringLiteral(":/themes/") + QLatin1String(id), nullptr);
            QVERIFY(t);
            const QString qss = renderStyleSheet(*t);
            QVERIFY2(!qss.contains(QStringLiteral("color: \"")), id);
            QVERIFY2(qss.contains(QStringLiteral("color: ") + t->color(QStringLiteral("text")).name()), id);
        }
    }

    void paletteFromColors()
    {
        const std::optional<Theme> t = loadTheme(QStringLiteral(":/themes/grimorio"), nullptr);
        QVERIFY(t);
        const QPalette p = themePalette(*t);
        QCOMPARE(p.color(QPalette::Active, QPalette::Highlight), QColor(QStringLiteral("#e0434f")));
        QCOMPARE(p.color(QPalette::Active, QPalette::Window), QColor(QStringLiteral("#2a1315")));
        QCOMPARE(p.color(QPalette::Active, QPalette::Base), QColor(QStringLiteral("#1d0c0e")));
        QCOMPARE(p.color(QPalette::Disabled, QPalette::Text), QColor(QStringLiteral("#c4aa90")));
    }

    void effectsLevelKeys()
    {
        for (EffectsLevel l : {EffectsLevel::Off, EffectsLevel::Reduced, EffectsLevel::Full})
            QCOMPARE(effectsLevelFromKey(effectsLevelKey(l)), std::optional<EffectsLevel>(l));
        QCOMPARE(effectsLevelKey(EffectsLevel::Full), QStringLiteral("completos"));
        QCOMPARE(effectsLevelKey(EffectsLevel::Reduced), QStringLiteral("reduzidos"));
        QCOMPARE(effectsLevelKey(EffectsLevel::Off), QStringLiteral("desligados"));
        QVERIFY(!effectsLevelFromKey(QStringLiteral("turbo")));
    }
};

QTEST_MAIN(TestTheme)
#include "tst_theme.moc"
