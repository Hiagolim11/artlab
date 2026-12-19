#pragma once

#include <QImage>
#include <QRect>
#include <QRegion>
#include <QString>
#include <Qt>

class Document;
struct OutlineOptions;
struct ColorReplaceOptions;
enum class RotateMethod;

// Operações na seleção do documento (de qualquer formato), ou na cel inteira se não houver seleção.
// Só os pixels dentro do formato mudam; ao copiar, os de fora saem transparentes.
// Cada uma é um passo de desfazer. Camada que não pode ser editada, ou nada a mudar → false, sem passo.

QImage copySelection(const Document& doc, int layer, int frame);              // retângulo envolvente; cel nula → transparente
bool deleteSelection(Document& doc, int layer, int frame);                    // "Apagar"
bool cutSelection(Document& doc, int layer, int frame, QImage* copied);       // "Recortar"
bool flipSelection(Document& doc, int layer, int frame, Qt::Orientation o);   // Qt::Horizontal = esquerda↔direita
bool rotateSelection(Document& doc, int layer, int frame, bool clockwise);   // gira 90° em torno do centro do retângulo envolvente
// "Girar N°" (Rotate.h): qualquer ângulo inteiro, positivo = horário, em torno do centro do retângulo envolvente.
// O que sai do sprite é cortado; a seleção acompanha o formato girado. 0° (ou 360°) → false.
bool rotateSelectionBy(Document& doc, int layer, int frame, int degrees, RotateMethod method);
bool outlineSelection(Document& doc, int layer, int frame, const OutlineOptions& o); // "Contorno" (Outline.h)
// "Trocar cor" (ColorReplace.h): na cel, nos quadros da camada ou no sprite todo, conforme o escopo;
// pula cels vazias e camadas ocultas ou travadas. Devolve quantos pixels mudaram (0 = nenhum passo).
int replaceColor(Document& doc, int layer, int frame, const ColorReplaceOptions& o);

// Ajuda compartilhada: empilha um comando composto com a diferença de pixels entre `before` e
// `after` (imagens do tamanho do sprite) dentro de `area`, mais a troca de seleção, se houver.
// Devolve false (sem passo) se nada mudou.
bool pushRegionEdit(Document& doc, int layer, int frame, const QImage& before, const QImage& after, const QRect& area,
                    const QRegion& selectionBefore, const QRegion& selectionAfter, const QString& text);
