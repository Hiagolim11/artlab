#pragma once

#include <QImage>
#include <QString>

#include "Blend.h"

class Document;

// Operações de camada que entram no desfazer como um passo cada. Devolvem false (ou -1) e não
// empilham nada quando não há o que mudar ou o índice é inválido.

// Nova camada vazia logo acima de `above` (-1 = no fundo). Acima de uma camada de grupo, entra no grupo; com a
// linha do grupo, entra no topo do grupo (abaixo da linha). Devolve o índice dela.
int addLayer(Document& doc, int above);
// Põe a camada num grupo novo ("Grupo N"), com a linha logo acima dela. Recusa linha de grupo e camada que já
// está num grupo (não há grupo dentro de grupo). Devolve o índice da linha do grupo.
int addGroup(Document& doc, int layer);
// Camada de referência com a imagem (ver Reference.h), no fundo (índice 0), opacidade 60%. Devolve 0, ou -1
// se a imagem é nula ou já há camadas demais. Os índices das outras camadas sobem um.
int addReferenceLayer(Document& doc, const QImage& image, const QString& name);
// Cópia da camada (propriedades e cels) logo acima dela; de um grupo, o grupo inteiro com outro número.
// Devolve o índice da cópia (da linha do grupo copiado).
int duplicateLayer(Document& doc, int layer);
// Recusa apagar a única camada (ou a última que não é linha de grupo). Apagar a linha de um grupo desfaz o
// grupo e mantém as camadas dele.
bool deleteLayer(Document& doc, int layer);
// O nome é aparado; vazio ou igual ao atual é recusado.
bool renameLayer(Document& doc, int layer, const QString& name);
// Arrastar: a camada vai para `to`. Com grupos, a linha de um grupo leva o grupo inteiro (e pula outro grupo em
// vez de entrar nele); uma camada entra num grupo se cair entre as camadas dele (ou logo abaixo de um grupo
// vazio) e, na borda de baixo, fica como estava. Devolve o índice final (da linha, para um grupo) ou -1.
int moveLayerTo(Document& doc, int from, int to);
bool moveLayer(Document& doc, int from, int to);
// Subir (+1) ou Descer (-1) um passo: na borda de um grupo a camada entra ou sai dele; um grupo anda inteiro e
// pula o grupo vizinho inteiro. Devolve o índice novo (pode ser o mesmo, ao entrar/sair) ou -1.
int moveLayerStep(Document& doc, int layer, int delta);
bool setLayerVisible(Document& doc, int layer, bool visible);
bool setLayerLocked(Document& doc, int layer, bool locked);
// Limitada a 0–100. Mudanças seguidas na mesma camada viram um passo só.
bool setLayerOpacity(Document& doc, int layer, int percent);
bool setLayerBlend(Document& doc, int layer, BlendMode mode);
// Desenha a camada sobre a de baixo (com a opacidade e o modo de mistura dela, ignorando se está visível) e a remove.
// A de baixo mantém nome e propriedades. Recusa a camada 0, camadas travadas, de referência, linhas de grupo e
// camadas de grupos diferentes.
bool mergeLayerDown(Document& doc, int layer);
