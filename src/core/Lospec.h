#pragma once

#include <QByteArray>
#include <QList>
#include <QRgb>
#include <QString>
#include <QUrl>

#include <optional>

// Paletas do Lospec (lospec.com/palette-list): o nome da paleta (slug) a partir do que a pessoa
// digitou ou colou, a URL do JSON e a leitura dele.

// "pico-8", " PICO-8 ", "https://lospec.com/palette-list/pico-8", ".../pico-8.json" ou com barra final
// → "pico-8". Vazio se não sobrar um nome válido ([a-z0-9-]+).
QString lospecSlug(const QString& input);

QUrl lospecUrl(const QString& slug, const QUrl& base = QUrl(QStringLiteral("https://lospec.com/palette-list/")));

struct LospecPalette
{
    QString name;
    QList<QRgb> colors; // opacas
};

// {"name": "...", "colors": ["rrggbb", ...]}. nullopt em erro, com a mensagem (pt-BR).
std::optional<LospecPalette> parseLospecJson(const QByteArray& json, QString* error);
