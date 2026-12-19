#include "Rotate.h"

#include <QTransform>

#include <cmath>
#include <numbers>
#include <vector>

namespace {

// Pixels ARGB32 com todo transparente igual a 0, para as comparações do Scale2x.
struct Grid
{
    std::vector<QRgb> px;
    int w = 0;
    int h = 0;

    QRgb at(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0u : px[size_t(y) * w + x]; }
};

Grid gridOf(const QImage& image)
{
    const QImage src = image.convertToFormat(QImage::Format_ARGB32);
    Grid g;
    g.w = src.width();
    g.h = src.height();
    g.px.resize(size_t(g.w) * g.h);
    for (int y = 0; y < g.h; ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        for (int x = 0; x < g.w; ++x)
            g.px[size_t(y) * g.w + x] = qAlpha(line[x]) == 0 ? 0u : line[x];
    }
    return g;
}

// A regra do EPX para o canto (qx, qy) de P, com A acima, B à direita, C à esquerda e D abaixo.
inline QRgb epx(QRgb P, QRgb A, QRgb B, QRgb C, QRgb D, int qx, int qy)
{
    if (qy == 0)
        return qx == 0 ? (C == A && C != D && A != B ? A : P) : (A == B && A != C && B != D ? B : P);
    return qx == 0 ? (D == C && D != B && C != A ? C : P) : (B == D && B != A && D != C ? D : P);
}

// Um nível acima de `at` (que lê o nível de baixo, w×h): o pixel (x, y) do nível 2w×2h.
template <typename At>
inline QRgb up(const At& at, int w, int h, int x, int y)
{
    if (x < 0 || y < 0 || x >= 2 * w || y >= 2 * h)
        return 0u;
    const int sx = x >> 1;
    const int sy = y >> 1;
    return epx(at(sx, sy), at(sx, sy - 1), at(sx + 1, sy), at(sx - 1, sy), at(sx, sy + 1), x & 1, y & 1);
}

Grid scaled(const Grid& g)
{
    Grid out;
    out.w = g.w * 2;
    out.h = g.h * 2;
    out.px.resize(size_t(out.w) * out.h);
    const auto at = [&g](int x, int y) { return g.at(x, y); };
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x)
            out.px[size_t(y) * out.w + x] = up(at, g.w, g.h, x, y);
    return out;
}

QImage imageOf(const Grid& g)
{
    QImage img(g.w, g.h, QImage::Format_ARGB32);
    for (int y = 0; y < g.h; ++y)
        std::copy_n(g.px.data() + size_t(y) * g.w, g.w, reinterpret_cast<QRgb*>(img.scanLine(y)));
    return img;
}

} // namespace

QImage scale2x(const QImage& image)
{
    return imageOf(scaled(gridOf(image)));
}

QImage rotatedImage(const QImage& image, int degrees, RotateMethod method, QPoint* offset)
{
    const int d = ((degrees % 360) + 360) % 360;
    const int w = image.width();
    const int h = image.height();
    if (offset)
        *offset = QPoint(0, 0);
    if (d == 0)
        return image.convertToFormat(QImage::Format_ARGB32);
    if (d == 180)
        return image.convertToFormat(QImage::Format_ARGB32).mirrored(true, true);
    if (d == 90 || d == 270) {
        if (offset)
            *offset = QPoint((w - h) / 2, (h - w) / 2);
        return image.convertToFormat(QImage::Format_ARGB32).transformed(QTransform().rotate(d == 90 ? 90 : -90));
    }

    const double a = d * std::numbers::pi / 180.0;
    const double c = std::cos(a);
    const double s = std::sin(a);
    const double cx = w / 2.0;
    const double cy = h / 2.0;
    const double hw = (std::abs(c) * w + std::abs(s) * h) / 2.0;
    const double hh = (std::abs(s) * w + std::abs(c) * h) / 2.0;
    constexpr double eps = 1e-6; // sem isso, 4.9999999 vira uma coluna a mais
    const int x0 = int(std::floor(cx - hw + eps));
    const int x1 = int(std::ceil(cx + hw - eps));
    const int y0 = int(std::floor(cy - hh + eps));
    const int y1 = int(std::ceil(cy + hh - eps));
    if (offset)
        *offset = QPoint(x0, y0);

    const Grid g = gridOf(image);
    Grid g2; // a 2× fica pronta; a 4× e a 8× são calculadas só onde há amostra
    if (method == RotateMethod::RotSprite)
        g2 = scaled(g);
    const auto at2 = [&g2](int x, int y) { return g2.at(x, y); };
    const auto at4 = [&](int x, int y) { return up(at2, g2.w, g2.h, x, y); };

    QImage out(x1 - x0, y1 - y0, QImage::Format_ARGB32);
    for (int j = 0; j < out.height(); ++j) {
        QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(j));
        const double qy = y0 + j + 0.5 - cy;
        for (int i = 0; i < out.width(); ++i) {
            // Centro do pixel de saída, girado de volta para a imagem original.
            const double qx = x0 + i + 0.5 - cx;
            const double sx = cx + qx * c + qy * s;
            const double sy = cy - qx * s + qy * c;
            if (method == RotateMethod::Nearest)
                line[i] = g.at(int(std::floor(sx)), int(std::floor(sy)));
            else
                line[i] = up(at4, 2 * g2.w, 2 * g2.h, int(std::floor(sx * 8)), int(std::floor(sy * 8)));
        }
    }
    return out;
}
