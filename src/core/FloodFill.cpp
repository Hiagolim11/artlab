#include "FloodFill.h"

#include <QCoreApplication>

#include <algorithm>
#include <cstdlib>
#include <vector>

#include "Document.h"
#include "PaintCommand.h"
#include "Sprite.h"

namespace {
QRgb normalized(QRgb c)
{
    return qAlpha(c) == 0 ? 0u : c;
}

int threshold(int tolerancePercent)
{
    return qRound(std::clamp(tolerancePercent, 0, 100) * 255 / 100.0);
}

bool matchWithin(QRgb a, QRgb b, int limit)
{
    a = normalized(a);
    b = normalized(b);
    return std::abs(qRed(a) - qRed(b)) <= limit && std::abs(qGreen(a) - qGreen(b)) <= limit
           && std::abs(qBlue(a) - qBlue(b)) <= limit && std::abs(qAlpha(a) - qAlpha(b)) <= limit;
}
} // namespace

bool colorsMatch(QRgb a, QRgb b, int tolerancePercent)
{
    return matchWithin(a, b, threshold(tolerancePercent));
}

std::vector<uint8_t> fillMask(const QImage& image, QPoint seed, int tolerancePercent, bool contiguous)
{
    if (!image.rect().contains(seed))
        return {};
    Q_ASSERT(image.format() == QImage::Format_ARGB32);
    const int w = image.width();
    const int h = image.height();
    const int limit = threshold(tolerancePercent);
    const QRgb target = image.pixel(seed);
    auto row = [&image](int y) { return reinterpret_cast<const QRgb*>(image.constScanLine(y)); };
    std::vector<uint8_t> mask(size_t(w) * size_t(h), 0);

    if (!contiguous) {
        for (int y = 0; y < h; ++y) {
            const QRgb* line = row(y);
            for (int x = 0; x < w; ++x)
                mask[size_t(y) * w + x] = matchWithin(line[x], target, limit) ? 1 : 0;
        }
        return mask;
    }
    // Por linhas, com pilha explícita (sem recursão).
    auto open = [&](int x, int y, const QRgb* line) {
        return !mask[size_t(y) * w + x] && matchWithin(line[x], target, limit);
    };
    std::vector<QPoint> stack{seed};
    while (!stack.empty()) {
        const QPoint p = stack.back();
        stack.pop_back();
        const QRgb* line = row(p.y());
        if (!open(p.x(), p.y(), line))
            continue;
        int left = p.x();
        while (left > 0 && open(left - 1, p.y(), line))
            --left;
        int right = p.x();
        while (right < w - 1 && open(right + 1, p.y(), line))
            ++right;
        for (int x = left; x <= right; ++x)
            mask[size_t(p.y()) * w + x] = 1;
        for (int ny : {p.y() - 1, p.y() + 1}) {
            if (ny < 0 || ny >= h)
                continue;
            const QRgb* next = row(ny);
            bool inRun = false;
            for (int x = left; x <= right; ++x) {
                const bool o = open(x, ny, next);
                if (o && !inRun)
                    stack.push_back({x, ny});
                inRun = o;
            }
        }
    }
    return mask;
}

QRect floodFill(QImage& image, QPoint seed, QRgb color, int tolerancePercent, bool contiguous)
{
    const std::vector<uint8_t> mask = fillMask(image, seed, tolerancePercent, contiguous);
    if (mask.empty())
        return {};
    const int w = image.width();
    int minX = w, minY = image.height(), maxX = -1, maxY = -1;
    for (int y = 0; y < image.height(); ++y) {
        const uint8_t* m = mask.data() + size_t(y) * w;
        QRgb* line = nullptr;
        for (int x = 0; x < w; ++x) {
            if (!m[x])
                continue;
            if (!line)
                line = reinterpret_cast<QRgb*>(image.scanLine(y)); // só destaca a imagem se for pintar
            if (line[x] == color)
                continue;
            line[x] = color;
            minX = std::min(minX, x);
            maxX = std::max(maxX, x);
            minY = std::min(minY, y);
            maxY = std::max(maxY, y);
        }
    }
    if (maxX < 0)
        return {};
    return QRect(QPoint(minX, minY), QPoint(maxX, maxY));
}

bool fillAt(Document& doc, int layer, int frame, QPoint seed, QRgb color, int tolerancePercent, bool contiguous)
{
    const Sprite& sprite = doc.sprite();
    if (!sprite.isEditable(layer, frame) || !QRect(QPoint(0, 0), sprite.size()).contains(seed))
        return false;
    QImage before = sprite.cel(layer, frame);
    if (before.isNull()) {
        before = QImage(sprite.size(), QImage::Format_ARGB32);
        before.fill(0);
    }
    QImage after = before; // compartilhado até o primeiro pixel pintado
    const QRect changed = floodFill(after, seed, color, tolerancePercent, contiguous);
    if (changed.isEmpty())
        return false;
    doc.undoStack().push(new PaintCommand(&doc, layer, frame, changed, before.copy(changed), after.copy(changed),
                                          QCoreApplication::translate("FloodFill", "Preencher")));
    return true;
}
