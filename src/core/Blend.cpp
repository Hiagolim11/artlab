#include "Blend.h"

#include <QCoreApplication>

#include <array>

namespace {

struct BlendInfo
{
    BlendMode mode;
    QPainter::CompositionMode composition;
    const char* key;
    const char* name;
};

constexpr std::array<BlendInfo, kBlendModeCount> kModes{{
    {BlendMode::Normal, QPainter::CompositionMode_SourceOver, "normal", QT_TRANSLATE_NOOP("Blend", "Normal")},
    {BlendMode::Multiply, QPainter::CompositionMode_Multiply, "multiply", QT_TRANSLATE_NOOP("Blend", "Multiplicar")},
    {BlendMode::Screen, QPainter::CompositionMode_Screen, "screen", QT_TRANSLATE_NOOP("Blend", "Tela")},
    {BlendMode::Overlay, QPainter::CompositionMode_Overlay, "overlay", QT_TRANSLATE_NOOP("Blend", "Sobrepor")},
    {BlendMode::Darken, QPainter::CompositionMode_Darken, "darken", QT_TRANSLATE_NOOP("Blend", "Escurecer")},
    {BlendMode::Lighten, QPainter::CompositionMode_Lighten, "lighten", QT_TRANSLATE_NOOP("Blend", "Clarear")},
    {BlendMode::ColorDodge, QPainter::CompositionMode_ColorDodge, "color-dodge",
     QT_TRANSLATE_NOOP("Blend", "Subexposição de cor")},
    {BlendMode::ColorBurn, QPainter::CompositionMode_ColorBurn, "color-burn",
     QT_TRANSLATE_NOOP("Blend", "Superexposição de cor")},
    {BlendMode::HardLight, QPainter::CompositionMode_HardLight, "hard-light", QT_TRANSLATE_NOOP("Blend", "Luz forte")},
    {BlendMode::SoftLight, QPainter::CompositionMode_SoftLight, "soft-light", QT_TRANSLATE_NOOP("Blend", "Luz suave")},
    {BlendMode::Difference, QPainter::CompositionMode_Difference, "difference", QT_TRANSLATE_NOOP("Blend", "Diferença")},
    {BlendMode::Exclusion, QPainter::CompositionMode_Exclusion, "exclusion", QT_TRANSLATE_NOOP("Blend", "Exclusão")},
    {BlendMode::Addition, QPainter::CompositionMode_Plus, "addition", QT_TRANSLATE_NOOP("Blend", "Adição")},
}};

const BlendInfo& info(BlendMode mode)
{
    const int i = int(mode);
    return kModes[size_t(i >= 0 && i < kBlendModeCount ? i : 0)];
}

} // namespace

QPainter::CompositionMode compositionMode(BlendMode mode)
{
    return info(mode).composition;
}

QString blendKey(BlendMode mode)
{
    return QString::fromLatin1(info(mode).key);
}

BlendMode blendFromKey(const QString& key)
{
    for (const BlendInfo& m : kModes)
        if (key == QLatin1String(m.key))
            return m.mode;
    return BlendMode::Normal;
}

QString blendName(BlendMode mode)
{
    return QCoreApplication::translate("Blend", info(mode).name);
}
