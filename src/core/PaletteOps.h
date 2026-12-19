#pragma once

#include <QList>
#include <QRgb>
#include <QString>

class Document;

constexpr int kMaxPaletteColors = 256;

// Troca as cores da paleta num passo de desfazer com o texto dado. Recusa (false) uma lista igual
// à atual ou com mais de kMaxPaletteColors cores.
bool setPaletteColors(Document& doc, const QList<QRgb>& colors, const QString& text);
// Acrescenta no fim as cores que ainda não estão na paleta (nem repetidas na lista), até kMaxPaletteColors,
// num passo de desfazer. Devolve quantas entraram; 0 = nenhum passo.
int addPaletteColors(Document& doc, const QList<QRgb>& colors, const QString& text);
