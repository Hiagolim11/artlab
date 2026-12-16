#pragma once

#include "Sprite.h"

#include <QString>

#include <memory>

constexpr int kPxaVersion = 1;

// Salva o projeto .pxa (zip com project.json + cels/<camada>_<quadro>.png).
// Gravação segura: escreve num temporário e renomeia. Em falha, devolve false e a mensagem.
bool savePxa(const Sprite& sprite, const QString& path, QString* error);

// Abre um .pxa. Em falha, devolve nullptr e a mensagem (em pt-BR).
// pixelBudget: soma máxima dos pixels das cels, conferida antes de decodificar (protege contra
// um arquivo pequeno que pediria uma alocação gigante). Acima dele, *tooLarge = true e quem chama
// pode perguntar e tentar de novo com um limite maior.
std::unique_ptr<Sprite> loadPxa(const QString& path, QString* error, qint64 pixelBudget = Sprite::kMaxProjectPixels,
                                bool* tooLarge = nullptr);
