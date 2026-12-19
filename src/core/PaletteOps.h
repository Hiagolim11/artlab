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
// Troca a cor `index` da paleta (passo "Editar cor"); false com índice inválido ou cor igual. Com a paleta ligada ao
// desenho, no mesmo passo troca também os pixels da cor antiga pela nova em todas as camadas de desenho (inclusive
// ocultas e travadas; referências não) e as variações de paleta que trocavam a cor antiga passam a trocar a nova.
// Cor antiga transparente só muda a paleta.
bool editPaletteColor(Document& doc, int index, QRgb color);
