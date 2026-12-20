#pragma once

#include "PaletteVariants.h"
#include "Skeleton.h"
#include "SpriteSlices.h"
#include "Tags.h"

#include <QList>

#include <optional>

class Document;
struct SpriteStructure;

constexpr int kMinFrameMs = 1;
constexpr int kMaxFrameMs = 60000;

// Operações de quadro que entram no desfazer como um passo cada. Devolvem false (ou -1) e não
// empilham nada quando não há o que mudar ou o índice é inválido.

// Para outras operações de estrutura (ex.: TilemapOps): avisa quem tem edição em andamento e devolve o retrato
// atual; pushStructureEdit empilha a troca entre os dois retratos como um passo de desfazer.
SpriteStructure beginStructureEdit(Document& doc);
void pushStructureEdit(Document& doc, SpriteStructure before, SpriteStructure after, const QString& text);

// Quadro novo logo depois de `after`, vazio ou com cópia das cels de `after`; herda a duração.
// Devolve o índice do quadro novo.
int addFrame(Document& doc, int after, bool duplicate);
// Quadro novo logo depois de `after` com a cel de cada camada ligada à de `after` (Sprite::linkedFrames).
// Passo "Duplicar quadro ligado". Devolve o índice do quadro novo.
int addLinkedFrame(Document& doc, int after);
// Cels ligadas na camada: `frames` (dois ou mais, sem repetir) passam a usar a imagem do menor deles. Recusa camada
// que não pode ser editada (Sprite::isEditable), índice inválido ou se já estão todos ligados. Passo "Ligar cels".
bool linkCels(Document& doc, int layer, const QList<int>& frames);
// Cada quadro de `frames` que tem cel ligada ganha a sua cópia. Recusa como linkCels ou se nenhum estava ligado.
// Passo "Desligar cels".
bool unlinkCels(Document& doc, int layer, const QList<int>& frames);
// Recusa apagar o único quadro.
bool deleteFrame(Document& doc, int frame);
bool moveFrame(Document& doc, int from, int to);
// Mesma duração (limitada a kMinFrameMs–kMaxFrameMs) em todos os quadros da lista. Recusa lista
// vazia, índice inválido ou nada a mudar. Chamadas seguidas com a mesma lista viram um passo só.
bool setFrameDuration(Document& doc, const QList<int>& frames, int ms);

// Tags de animação. Recusam faixa fora dos quadros, from > to ou quadros que já têm outra tag (a
// mensagem vai para error). Nome vazio vira "Tag N". Mantêm as tags ordenadas por from.
// Devolve o índice da tag nova, ou −1. Passo "Nova tag".
int addTag(Document& doc, FrameTag tag, QString* error = nullptr);
// "Editar tag"; false também se nada muda.
bool setTag(Document& doc, int index, FrameTag tag, QString* error = nullptr);
// "Apagar tag".
bool removeTag(Document& doc, int index);

// Troca a lista de slices num passo de Desfazer com o texto dado ("Nova slice", "Editar slices"). Cada slice passa
// por clampSlice (as que somem saem da lista), nome vazio vira "Slice N" (N = posição + 1) e só as primeiras
// kMaxSlices ficam. false se a lista final é igual à atual.
bool setSlices(Document& doc, std::vector<SpriteSlice> slices, const QString& text);

// Troca o esqueleto (nullopt = sem esqueleto) num passo de Desfazer com o texto dado ("Esqueleto padrão",
// "Mover junta"…). Nenhum pixel muda. false e nada empilhado se é igual ao atual.
bool setSkeleton(Document& doc, std::optional<SpriteSkeleton> skeleton, const QString& text);

// Troca as variações de paleta num passo de Desfazer com o texto dado. Cada uma passa por cleanVariant, nome vazio
// vira "Variação N" e só as primeiras kMaxPaletteVariants ficam. false se a lista final é igual à atual.
bool setPaletteVariants(Document& doc, std::vector<PaletteVariant> variants, const QString& text);
// Imagem › Paleta ligada ao desenho: passo "Paleta ligada ao desenho"; false se já está assim.
bool setPaletteLinked(Document& doc, bool on);
