#pragma once

#include <QString>

#include <memory>

class Sprite;

constexpr int kPxaVersion = 1;

// Salva o projeto .pxa (zip com project.json + cels/<camada>_<quadro>.png).
// Gravação segura: escreve num temporário e renomeia. Em falha, devolve false e a mensagem.
bool savePxa(const Sprite& sprite, const QString& path, QString* error);

// Abre um .pxa. Em falha, devolve nullptr e a mensagem (em pt-BR).
std::unique_ptr<Sprite> loadPxa(const QString& path, QString* error);
