#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRgb>

#include "Brush.h"
#include "Ink.h"
#include "PixelPerfect.h"
#include "Symmetry.h"

class Document;

struct StrokeOptions
{
    BrushOptions brush;
    SymmetryOptions symmetry;
    bool wrap = false; // modo ladrilho: o que sai por uma borda entra pela outra
    Ink ink = Ink::Normal; // só no modo Paint
    int shadeStep = -1;    // Sombrear: −1 = uma cor para a esquerda da paleta, +1 = para a direita
};

// Um traço de lápis ou borracha, com o pincel, a simetria e o pixel-perfect de StrokeOptions. Pinta direto na cel enquanto acontece e,
// em finish(), empilha um único PaintCommand com a região alterada.
class StrokeSession
{
public:
    enum class Mode { Paint, Erase };

    StrokeSession(Document& doc, int layer, int frame, QRgb color, Mode mode, const StrokeOptions& options = {});
    ~StrokeSession();
    StrokeSession(const StrokeSession&) = delete;
    StrokeSession& operator=(const StrokeSession&) = delete;

    bool isActive() const { return active_; }
    void addPoint(QPoint pixel);
    bool finish();
    // Desiste do traço: a cel volta ao que era antes (sem cel, se não havia) e nada vai para o
    // desfazer. Depois dele finish() devolve false.
    void cancel();

private:
    Document& doc_;
    int layer_;
    int frame_;
    QRgb color_;
    Mode mode_;
    StrokeOptions options_;
    bool pixelPerfect_ = false;
    PixelPerfectFilter filter_;
    bool active_ = false;
    bool finished_ = false;
    bool hasLast_ = false;
    QPoint last_;
    QImage before_;
    bool hadCel_ = true;
    QRect dirty_;
};
