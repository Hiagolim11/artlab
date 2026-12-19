#include "Document.h"

#include <algorithm>

#include "FileIO.h"

#include "Sprite.h"

Document::Document(std::unique_ptr<Sprite> sprite, QObject* parent)
    : QObject(parent)
    , sprite_(std::move(sprite))
{
    Q_ASSERT(sprite_);
    connect(&undoStack_, &QUndoStack::cleanChanged, this, [this](bool clean) { emit modifiedChanged(!clean); });
}

Document::~Document() = default;

void Document::setFilePath(const QString& path)
{
    if (path == filePath_)
        return;
    filePath_ = path;
    emit filePathChanged(path);
}

QString Document::displayName() const
{
    if (filePath_.isEmpty())
        return tr("Sem título");
    return displayFileName(filePath_);
}

void Document::notifyPixelsChanged(int layer, int frame, const QRect& rect)
{
    // Quadros com a cel ligada mudaram junto.
    const QList<int> frames = sprite_->linkedFrames(layer, frame);
    if (frames.size() <= 1) {
        emit pixelsChanged(layer, frame, rect);
        return;
    }
    for (int f : frames)
        emit pixelsChanged(layer, f, rect);
}

void Document::setSelection(const QRegion& region)
{
    QRegion clipped = region.intersected(QRect(QPoint(0, 0), sprite_->size()));
    if (clipped.isEmpty())
        clipped = QRegion();
    if (clipped == selection_)
        return;
    selection_ = clipped;
    emit selectionChanged(selection_);
}

void Document::setOnion(const OnionSettings& onion)
{
    OnionSettings o = onion;
    o.before = std::clamp(o.before, 0, 10);
    o.after = std::clamp(o.after, 0, 10);
    o.opacityPercent = std::clamp(o.opacityPercent, 0, 100);
    if (o == sprite_->onion())
        return;
    sprite_->onion() = o;
    emit onionChanged();
}
