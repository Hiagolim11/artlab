#pragma once

#include <QList>

class Document;

constexpr int kMinFrameMs = 1;
constexpr int kMaxFrameMs = 60000;

// Operações de quadro que entram no desfazer como um passo cada. Devolvem false (ou -1) e não
// empilham nada quando não há o que mudar ou o índice é inválido.

// Quadro novo logo depois de `after`, vazio ou com cópia das cels de `after`; herda a duração.
// Devolve o índice do quadro novo.
int addFrame(Document& doc, int after, bool duplicate);
// Recusa apagar o único quadro.
bool deleteFrame(Document& doc, int frame);
bool moveFrame(Document& doc, int from, int to);
// Mesma duração (limitada a kMinFrameMs–kMaxFrameMs) em todos os quadros da lista. Recusa lista
// vazia, índice inválido ou nada a mudar. Chamadas seguidas com a mesma lista viram um passo só.
bool setFrameDuration(Document& doc, const QList<int>& frames, int ms);
