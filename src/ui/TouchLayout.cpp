#include "TouchLayout.h"

TouchLayout chooseTouchLayout(QSize windowSize)
{
    const int w = windowSize.width();
    const int h = windowSize.height();
    if (w >= 900 && h >= 600)
        return TouchLayout::Tablet;
    if (h < 500 && w >= 600)
        return TouchLayout::Landscape;
    return TouchLayout::Portrait;
}
