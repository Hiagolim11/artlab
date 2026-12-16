#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRgb>

#include "StrokeSession.h"

class Document;

enum class ShapeKind { Line, Rectangle, Ellipse };

struct ShapeOptions
{
    ShapeKind kind = ShapeKind::Line;
    bool filled = false; // ignorado na linha
    StrokeOptions stroke; // pincel e simetria (pixel-perfect não se aplica)
};

// Linha, retângulo ou elipse sendo arrastado: a prévia é desenhada direto na cel e,
// em commit(), vira um único PaintCommand.
class ShapeSession
{
public:
    ShapeSession(Document& doc, int layer, int frame, QRgb color, const ShapeOptions& options);
    ~ShapeSession(); // cancela se não houve commit
    ShapeSession(const ShapeSession&) = delete;
    ShapeSession& operator=(const ShapeSession&) = delete;

    bool isActive() const { return active_; }
    void update(QPoint from, QPoint to, bool constrain); // desfaz a prévia anterior e desenha a nova
    bool commit();                                       // "Linha", "Retângulo" ou "Elipse"; false se nada mudou
    void cancel();                                       // devolve a cel ao estado do início

private:
    QList<QPoint> shapePoints(QPoint from, QPoint to, bool constrain) const;
    void restorePreview();

    Document& doc_;
    int layer_;
    int frame_;
    QRgb color_;
    ShapeOptions options_;
    bool active_ = false;
    bool done_ = false;
    bool hadCel_ = false;
    QImage original_; // a cel no início (compartilhada até a primeira escrita)
    QRect preview_;   // área escrita pela prévia atual
};
