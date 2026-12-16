#include "Document.h"

#include <algorithm>

#include <QFileInfo>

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
    return QFileInfo(filePath_).fileName();
}

void Document::notifyPixelsChanged(int layer, int frame, const QRect& rect)
{
    emit pixelsChanged(layer, frame, rect);
}

void Document::setSelection(const QRect& rect)
{
    QRect clipped = rect.normalized().intersected(QRect(QPoint(0, 0), sprite_->size()));
    if (clipped.isEmpty())
        clipped = QRect();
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
