#include "NewSprite.h"

#include "Sprite.h"

std::unique_ptr<Sprite> createSprite(const NewSpriteOptions& options)
{
    auto sprite = Sprite::create(options.width, options.height);
    if (sprite && options.background)
        sprite->ensureCel(0, 0).fill(*options.background);
    return sprite;
}
