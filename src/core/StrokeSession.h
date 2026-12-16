#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRgb>

class Document;

// Um traço de lápis ou borracha (1 px). Pinta direto na cel enquanto acontece e,
// em finish(), empilha um único PaintCommand com a região alterada.
class StrokeSession
{
public:
    enum class Mode { Paint, Erase };

    StrokeSession(Document& doc, int layer, int frame, QRgb color, Mode mode);
    ~StrokeSession();
    StrokeSession(const StrokeSession&) = delete;
    StrokeSession& operator=(const StrokeSession&) = delete;

    bool isActive() const { return active_; }
    void addPoint(QPoint pixel);
    bool finish();

private:
    Document& doc_;
    int layer_;
    int frame_;
    QRgb color_;
    Mode mode_;
    bool active_ = false;
    bool finished_ = false;
    bool hasLast_ = false;
    QPoint last_;
    QImage before_;
    QRect dirty_;
};
