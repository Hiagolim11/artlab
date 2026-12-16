#pragma once

#include <QImage>
#include <QRect>
#include <QUndoCommand>

class Document;

// Troca uma região de uma cel entre "antes" e "depois". Guarda só a região alterada.
class PaintCommand : public QUndoCommand
{
public:
    PaintCommand(Document* doc, int layer, int frame, const QRect& rect, QImage before, QImage after,
                 const QString& text, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

    QRect rect() const { return rect_; }

private:
    void apply(const QImage& patch);

    Document* doc_;
    int layer_;
    int frame_;
    QRect rect_;
    QImage before_;
    QImage after_;
};

// Copia `patch` (ARGB32) para `dst` em `at`, pixel a pixel, sem mistura nem conversão.
void copyPixels(QImage& dst, const QImage& patch, QPoint at);
