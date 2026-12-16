#include "Document.h"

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
