#pragma once

#include <QImage>
#include <QRect>
#include <QString>
#include <Qt>

class Document;
struct OutlineOptions;
struct ColorReplaceOptions;

// Operações na seleção do documento, ou na cel inteira se não houver seleção.
// Cada uma é um passo de desfazer. Camada que não pode ser editada, ou nada a mudar → false, sem passo.

QImage copySelection(const Document& doc, int layer, int frame);              // cel nula → transparente
bool deleteSelection(Document& doc, int layer, int frame);                    // "Apagar"
bool cutSelection(Document& doc, int layer, int frame, QImage* copied);       // "Recortar"
bool flipSelection(Document& doc, int layer, int frame, Qt::Orientation o);   // Qt::Horizontal = esquerda↔direita
bool rotateSelection(Document& doc, int layer, int frame, bool clockwise);   // gira 90° em torno do centro da região
bool outlineSelection(Document& doc, int layer, int frame, const OutlineOptions& o); // "Contorno" (Outline.h)
// "Trocar cor" (ColorReplace.h): na cel, nos quadros da camada ou no sprite todo, conforme o escopo;
// pula cels vazias e camadas ocultas ou travadas. Devolve quantos pixels mudaram (0 = nenhum passo).
int replaceColor(Document& doc, int layer, int frame, const ColorReplaceOptions& o);

// Ajuda compartilhada: empilha um comando composto com a diferença de pixels entre `before` e
// `after` (imagens do tamanho do sprite) dentro de `area`, mais a troca de seleção, se houver.
// Devolve false (sem passo) se nada mudou.
bool pushRegionEdit(Document& doc, int layer, int frame, const QImage& before, const QImage& after, const QRect& area,
                    const QRect& selectionBefore, const QRect& selectionAfter, const QString& text);
