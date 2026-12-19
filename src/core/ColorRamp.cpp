#include "ColorRamp.h"

#include <QColor>

#include <algorithm>
#include <cmath>

namespace {

// Gira h (graus) em direção a target, no máximo `amount` graus, pelo caminho mais curto.
double hueToward(double h, double target, double amount)
{
    const double delta = std::fmod(target - h + 540.0, 360.0) - 180.0; // (-180, 180]
    const double step = std::copysign(std::min(std::abs(delta), amount), delta);
    return std::fmod(h + step + 360.0, 360.0);
}

} // namespace

QList<QRgb> colorRamp(const RampOptions& o)
{
    const int count = std::clamp(o.count, 2, 16);
    const QColor base = QColor::fromRgb(o.base);
    const double hue = base.hslHueF(); // -1 = sem matiz (cinza)
    const double s = base.hslSaturationF();
    const double l = base.lightnessF();
    const double range = std::clamp(o.lightnessRange, 20, 95) / 100.0;
    const double low = std::min(l, std::max(0.05, l - range / 2));
    const double high = std::max(l, std::min(0.95, l + range / 2));
    const double hueShift = std::clamp(o.hueShift, 0, 90);
    const double loss = std::clamp(o.saturationLoss, 0, 50) / 100.0;
    const double mid = (count - 1) / 2.0;

    QList<QRgb> colors;
    for (int i = 0; i < count; ++i) {
        if (i == mid) {
            colors.append(o.base | 0xff000000u);
            continue;
        }
        const double u = (i - mid) / mid; // -1 (mais escura) … 1 (mais clara)
        const double a = std::abs(u);
        const double li = u < 0 ? l + (low - l) * a : l + (high - l) * a;
        const double si = std::max(0.0, s - loss * a);
        double hi = 0;
        if (hue >= 0)
            hi = hueToward(hue * 360.0, u < 0 ? 240.0 : 60.0, hueShift * a) / 360.0;
        colors.append(QColor::fromHslF(float(hi), float(si), float(li)).rgb());
    }
    return colors;
}
