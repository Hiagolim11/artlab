#include "StudioOps.h"

#include <QCoreApplication>

#include <algorithm>
#include <limits>

#include "Composite.h"
#include "Document.h"
#include "FrameOps.h"
#include "Sprite.h"

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("StudioOps", text);
}

QImage transparentImage(QSize size)
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    return img;
}

// Copia src (ARGB32) para dst (ARGB32) com o canto de src em `at`; o que sai de dst é ignorado.
void blitInto(QImage& dst, const QImage& src, QPoint at)
{
    const QRect area = QRect(at, src.size()).intersected(dst.rect());
    if (area.isEmpty())
        return;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        const QRgb* from = reinterpret_cast<const QRgb*>(src.constScanLine(y - at.y())) + (area.left() - at.x());
        QRgb* to = reinterpret_cast<QRgb*>(dst.scanLine(y)) + area.left();
        std::copy(from, from + area.width(), to);
    }
}

QString foldName(const QString& s)
{
    const QString d = s.toLower().normalized(QString::NormalizationForm_D);
    QString out;
    bool pendingUnderscore = false;
    for (const QChar c : d) {
        if (c.category() == QChar::Mark_NonSpacing)
            continue;
        const char16_t u = c.unicode();
        const bool keep = (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9') || u == '_';
        if (keep) {
            if (pendingUnderscore && !out.isEmpty())
                out += QLatin1Char('_');
            pendingUnderscore = false;
            out += c;
        } else if (c.isSpace() || u == '-') {
            pendingUnderscore = true;
        }
    }
    while (out.endsWith(QLatin1Char('_')))
        out.chop(1);
    return out;
}

bool pixelLayer(const Sprite& s, int layer)
{
    if (layer < 0 || layer >= s.layerCount())
        return false;
    const LayerInfo& info = s.layer(layer);
    return !info.group && !info.isReference() && !info.isTilemap() && !info.locked;
}

} // namespace

QImage studioBaseImage(const Sprite& s, int frame)
{
    // compositeFrame não desenha a imagem de referência (as cels dela ficam vazias).
    return compositeFrame(s, frame);
}

QRect characterBounds(const QImage& img)
{
    if (img.isNull())
        return {};
    const QImage argb = img.convertToFormat(QImage::Format_ARGB32);
    int left = argb.width(), right = -1, top = argb.height(), bottom = -1;
    for (int y = 0; y < argb.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(argb.constScanLine(y));
        for (int x = 0; x < argb.width(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;
            left = std::min(left, x);
            right = std::max(right, x);
            top = std::min(top, y);
            bottom = std::max(bottom, y);
        }
    }
    if (right < 0)
        return {};
    return QRect(QPoint(left, top), QPoint(right, bottom));
}

QRect aiCropRect(const QImage& base, int maxSide)
{
    const QRect character = characterBounds(base);
    if (character.isNull())
        return {};
    const int side = std::max(character.width(), character.height());
    if (side > maxSide)
        return {};
    int margin = std::max(4, (side + 3) / 4);
    margin = std::min(margin, (maxSide - side) / 2);
    return character.adjusted(-margin, -margin, margin, margin);
}

QImage cropPadded(const QImage& img, const QRect& r)
{
    if (r.isEmpty())
        return {};
    QImage out = transparentImage(r.size());
    blitInto(out, img.convertToFormat(QImage::Format_ARGB32), -r.topLeft());
    return out;
}

QImage placeResult(const QImage& result, const QRect& crop, QSize canvas)
{
    QImage out = transparentImage(canvas);
    if (result.isNull())
        return out;
    const QPoint at = crop.topLeft()
                      + QPoint((crop.width() - result.width()) / 2, (crop.height() - result.height()) / 2);
    blitInto(out, result.convertToFormat(QImage::Format_ARGB32), at);
    return out;
}

QImage snapToPalette(const QImage& img, const QList<QRgb>& palette)
{
    QList<QRgb> opaque;
    for (QRgb c : palette)
        if (qAlpha(c) >= 128)
            opaque << qRgb(qRed(c), qGreen(c), qBlue(c));
    QImage out = img.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < out.height(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const QRgb c = line[x];
            if (qAlpha(c) < 128) {
                line[x] = 0;
                continue;
            }
            if (opaque.isEmpty()) {
                line[x] = qRgba(qRed(c), qGreen(c), qBlue(c), 255);
                continue;
            }
            QRgb best = opaque.first();
            int bestDist = std::numeric_limits<int>::max();
            for (QRgb p : opaque) {
                const int dr = qRed(c) - qRed(p), dg = qGreen(c) - qGreen(p), db = qBlue(c) - qBlue(p);
                const int dist = 2 * dr * dr + 4 * dg * dg + 3 * db * db;
                if (dist < bestDist) {
                    bestDist = dist;
                    best = p;
                }
            }
            line[x] = best | 0xFF000000u;
        }
    }
    return out;
}

QString studioTagName(const QString& action, const std::vector<FrameTag>& tags)
{
    constexpr int kMax = 32;
    QString base = foldName(action).left(kMax);
    while (base.endsWith(QLatin1Char('_')))
        base.chop(1);
    if (base.isEmpty())
        base = QStringLiteral("animacao");
    auto taken = [&](const QString& name) {
        return std::any_of(tags.begin(), tags.end(), [&](const FrameTag& t) {
            return t.name.compare(name, Qt::CaseInsensitive) == 0;
        });
    };
    if (!taken(base))
        return base;
    for (int n = 2;; ++n) {
        const QString suffix = QStringLiteral("_%1").arg(n);
        const QString name = base.left(kMax - int(suffix.size())) + suffix;
        if (!taken(name))
            return name;
    }
}

int addTakeToProject(Document& doc, const StudioTake& take, int currentLayer, QString* tagName)
{
    const Sprite& s = doc.sprite();
    if (take.frames.empty())
        return -1;
    for (const QImage& f : take.frames)
        if (f.size() != s.size())
            return -1;
    const int count = int(take.frames.size());
    if (s.frameCount() + count > Sprite::kMaxFrames)
        return -1;
    const bool useCurrent = pixelLayer(s, currentLayer);
    if (!useCurrent && s.layerCount() >= Sprite::kMaxLayers)
        return -1;
    qint64 cels = count;
    for (int l = 0; l < s.layerCount(); ++l)
        for (int f = 0; f < s.frameCount(); ++f)
            cels += s.cel(l, f).isNull() ? 0 : 1;
    if (cels * s.width() * s.height() > Sprite::kMaxProjectPixels)
        return -1;

    SpriteStructure before = beginStructureEdit(doc);
    SpriteStructure next = before;
    const int first = int(next.frames.size());
    const int total = first + count;
    const int ms = std::clamp(take.frameMs, kMinFrameMs, kMaxFrameMs);
    for (int i = 0; i < count; ++i)
        next.frames.push_back(FrameInfo{ms});
    for (LayerData& layer : next.layers) {
        if (layer.links.size() == layer.cels.size())
            layer.links.resize(size_t(total), 0);
        else
            layer.links.clear();
        layer.cels.resize(size_t(total));
    }
    int target = currentLayer;
    if (!useCurrent) {
        LayerData layer;
        layer.info.name = tr("Animação");
        layer.cels.resize(size_t(total));
        next.layers.push_back(std::move(layer));
        target = int(next.layers.size()) - 1;
    }
    for (int i = 0; i < count; ++i)
        next.layers[size_t(target)].cels[size_t(first + i)] = take.frames[size_t(i)].convertToFormat(QImage::Format_ARGB32);

    const QString name = studioTagName(take.name, next.tags);
    FrameTag tag;
    tag.name = name;
    tag.from = first;
    tag.to = total - 1;
    tag.color = defaultTagColor(int(next.tags.size()));
    next.tags.push_back(tag);
    std::sort(next.tags.begin(), next.tags.end(), [](const FrameTag& a, const FrameTag& b) { return a.from < b.from; });

    pushStructureEdit(doc, std::move(before), std::move(next), tr("Adicionar animação '%1'").arg(name));
    if (tagName)
        *tagName = name;
    return first;
}
