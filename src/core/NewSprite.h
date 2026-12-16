#pragma once

#include <QRgb>

#include <memory>
#include <optional>

class Sprite;

struct NewSpriteOptions
{
    int width = 32;
    int height = 32;
    std::optional<QRgb> background;
};

// Cria o sprite; com fundo, preenche a cel (0, 0). nullptr se o tamanho for inválido.
std::unique_ptr<Sprite> createSprite(const NewSpriteOptions& options);
