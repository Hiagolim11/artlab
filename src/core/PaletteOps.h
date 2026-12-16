#pragma once

#include <QList>
#include <QRgb>
#include <QString>

class Document;

constexpr int kMaxPaletteColors = 256;

// Troca as cores da paleta num passo de desfazer com o texto dado. Recusa (false) uma lista igual
// à atual ou com mais de kMaxPaletteColors cores.
bool setPaletteColors(Document& doc, const QList<QRgb>& colors, const QString& text);
