#pragma once

#include <QColor>
#include <QHash>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QPalette>
#include <QString>
#include <QStringList>

#include <optional>

// Nível dos efeitos animados da moldura do programa.
enum class EffectsLevel { Off, Reduced, Full };
QString effectsLevelKey(EffectsLevel level); // "desligados" "reduzidos" "completos"
std::optional<EffectsLevel> effectsLevelFromKey(const QString& key);

// Um efeito da lista do tema: o tipo e os parâmetros (o resto do objeto JSON).
struct EffectSpec
{
    QString type;
    QJsonObject params;
};

// Pacote de tema (theme.json + style.qss + imagens), já validado.
struct Theme
{
    QString id, name, description;
    QString dir; // ":/themes/cripta" ou caminho absoluto, sem barra no fim
    QHash<QString, QColor> colors;
    QString headFont, textFont;
    int headSize = 24, textSize = 15;
    QString styleSheetTemplate; // style.qss como está no arquivo
    QImage backdrop;            // ladrilho do fundo
    int panelSlice = 12, titleSlice = 12;
    bool titleIcon = false;     // caveira antes do título dos painéis
    QColor titleInitial;        // inválida = primeira letra na cor do texto
    QList<EffectSpec> effects;  // na ordem de pintura

    QColor color(const QString& key) const;   // chave ausente → #ff00ff
    QString path(const QString& file) const;  // dir + "/" + file
};

const QStringList& requiredColorKeys(); // bg menu panel panel2 line edge hi text muted accent accent2
const QStringList& toolIconKeys();      // pencil eraser bucket line rectangle ellipse select move eyedropper

// Lê e valida o pacote em `dir`. Em erro devolve nullopt e a mensagem (pt-BR) em `error`.
std::optional<Theme> loadTheme(const QString& dir, QString* error);
// style.qss com as variáveis @{...} trocadas pelos valores do tema.
QString renderStyleSheet(const Theme& theme);
QPalette themePalette(const Theme& theme);
