#pragma once

#include <QImage>
#include <QString>

#include "Blend.h"

class Document;

// Operações de camada que entram no desfazer como um passo cada. Devolvem false (ou -1) e não
// empilham nada quando não há o que mudar ou o índice é inválido.

// Nova camada vazia logo acima de `above` (-1 = no fundo). Devolve o índice dela.
int addLayer(Document& doc, int above);
// Camada de referência com a imagem (ver Reference.h), no fundo (índice 0), opacidade 60%. Devolve 0, ou -1
// se a imagem é nula ou já há camadas demais. Os índices das outras camadas sobem um.
int addReferenceLayer(Document& doc, const QImage& image, const QString& name);
// Cópia da camada (propriedades e cels) logo acima dela. Devolve o índice da cópia.
int duplicateLayer(Document& doc, int layer);
// Recusa apagar a única camada.
bool deleteLayer(Document& doc, int layer);
// O nome é aparado; vazio ou igual ao atual é recusado.
bool renameLayer(Document& doc, int layer, const QString& name);
bool moveLayer(Document& doc, int from, int to);
bool setLayerVisible(Document& doc, int layer, bool visible);
bool setLayerLocked(Document& doc, int layer, bool locked);
// Limitada a 0–100. Mudanças seguidas na mesma camada viram um passo só.
bool setLayerOpacity(Document& doc, int layer, int percent);
bool setLayerBlend(Document& doc, int layer, BlendMode mode);
// Desenha a camada sobre a de baixo (com a opacidade e o modo de mistura dela, ignorando se está visível) e a remove.
// A de baixo mantém nome e propriedades. Recusa a camada 0, camadas travadas e camadas de referência.
bool mergeLayerDown(Document& doc, int layer);
