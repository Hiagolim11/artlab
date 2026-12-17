#pragma once

#include <QList>
#include <QRgb>
#include <QString>

#include <optional>
#include <vector>

// Sentido em que a tag toca: para frente, ao contrário, ou vai e volta (sem repetir as pontas).
enum class TagDirection { Forward, Reverse, PingPong };

// Tag de animação: um nome para os quadros from..to (inclusive), com cor e sentido. As tags de um
// sprite nunca se sobrepõem e ficam ordenadas por from.
struct FrameTag
{
    QString name;
    int from = 0;
    int to = 0;
    QRgb color = qRgb(0xC0, 0x3A, 0x3A);
    TagDirection direction = TagDirection::Forward;

    bool operator==(const FrameTag&) const = default;
};

// "forward" | "reverse" | "pingpong" (as chaves do .pxa e do JSON do Aseprite).
QString tagDirectionKey(TagDirection direction);
std::optional<TagDirection> tagDirectionFromKey(const QString& key);

// Os quadros de uma volta da tag, na ordem em que tocam (2–4 vai e volta: 2, 3, 4, 3).
QList<int> tagSequence(const FrameTag& tag);

// Quadro novo na posição index: as tags depois dele andam uma casa; a tag que tem index−1 cresce.
void shiftTagsForInsert(std::vector<FrameTag>& tags, int index);
// Quadro index apagado: as tags depois dele voltam uma casa; a que o tinha diminui e some se esvaziar.
void shiftTagsForErase(std::vector<FrameTag>& tags, int index);

// Índice da primeira tag (menos ignore) que tem algum quadro em from..to; −1 se nenhuma.
int overlappingTag(const std::vector<FrameTag>& tags, int from, int to, int ignore = -1);

// Cor sugerida para a tag número n (8 cores em ciclo).
QRgb defaultTagColor(int n);
