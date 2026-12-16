#pragma once

#include "Theme.h"

#include <QImage>
#include <QRect>
#include <QRectF>

class QPainter;

// Tipos de efeito que o programa sabe desenhar:
// moss cobweb chain torch embers goldFrame runes blood ribbon candles.
bool isKnownEffect(const QString& type);

// Fundo da área de trabalho (ladrilho do tema) e efeitos da moldura, em função do tempo.
// Nunca pinta dentro do retângulo do sprite. Mesmo instante, mesma imagem.
//  - Desligados: tudo como em t = 0, sem partículas.
//  - Reduzidos: só os brilhos animam; sem partículas; correntes paradas.
//  - Completos: tudo anima.
class Backdrop
{
public:
    void setTheme(const Theme& theme); // cópia; tipos desconhecidos são ignorados
    void clearTheme();                 // fundo liso #202020
    bool hasTheme() const { return hasTheme_; }
    void setLevel(EffectsLevel level);
    EffectsLevel level() const { return level_; }
    bool animates() const;             // algum efeito muda com o tempo neste nível

    // Pinta em `area` (ladrilho alinhado à origem de `area`), recortado fora de `sprite`, no instante t (s).
    void paint(QPainter& p, const QRect& area, const QRectF& sprite, double t) const;

private:
    void rebuildCache(const QSize& size, const QRectF& sprite, qreal dpr) const;
    void paintEffects(QPainter& p, const QRectF& area, const QRectF& sprite, double t, bool staticPass) const;

    Theme theme_;
    bool hasTheme_ = false;
    bool spriteDependent_ = false; // algum efeito acompanha o sprite (moldura, runas)
    EffectsLevel level_ = EffectsLevel::Full;
    quint64 serial_ = 1;           // muda a cada setTheme/setLevel

    // Cache do fundo e das partes paradas.
    mutable QImage cache_;
    mutable quint64 cacheSerial_ = 0;
    mutable QRectF cacheSprite_;
};
