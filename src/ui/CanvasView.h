#pragma once

#include "ViewTransform.h"

#include <QImage>
#include <QPoint>
#include <QRgb>
#include <QWidget>

#include <memory>

class Document;
class StrokeSession;

enum class Tool { Pencil, Eraser };

// Área de desenho: mostra o quadro atual ampliado sem suavização e recebe
// lápis/borracha (mouse ou mesa digitalizadora), zoom pela roda e arrasto da vista.
// Quem chama garante que o Document vive mais que a vista ou chama
// setDocument(nullptr) antes de destruí-lo.
class CanvasView : public QWidget
{
    Q_OBJECT
public:
    explicit CanvasView(QWidget* parent = nullptr);
    ~CanvasView() override;

    void setDocument(Document* doc); // nullptr permitido; reseta e aplica fit()
    Document* document() const { return doc_; }

    void setTool(Tool t) { tool_ = t; }
    Tool tool() const { return tool_; }
    void setColors(QRgb primary, QRgb secondary);
    void setCurrentLayer(int l);
    void setCurrentFrame(int f);
    void setGridVisible(bool on);
    bool gridVisible() const { return gridVisible_; }

    ViewTransform& view() { return view_; }

public slots:
    void zoomToFit();
    void zoomTo100();
    void zoomIn();
    void zoomOut();

signals:
    void hoverPixelChanged(QPoint pixel, bool insideSprite);
    void zoomChanged(int zoom);

protected:
    void paintEvent(QPaintEvent* ev) override;
    void resizeEvent(QResizeEvent* ev) override;
    void showEvent(QShowEvent* ev) override;
    void mousePressEvent(QMouseEvent* ev) override;
    void mouseMoveEvent(QMouseEvent* ev) override;
    void mouseReleaseEvent(QMouseEvent* ev) override;
    void wheelEvent(QWheelEvent* ev) override;
    void tabletEvent(QTabletEvent* ev) override;
    void keyPressEvent(QKeyEvent* ev) override;
    void keyReleaseEvent(QKeyEvent* ev) override;
    void leaveEvent(QEvent* ev) override;
    void focusOutEvent(QFocusEvent* ev) override;

private:
    void pressAt(QPointF pos, Qt::MouseButton button);
    void moveTo(QPointF pos);
    void releaseButton(Qt::MouseButton button);
    void endStroke();
    void updateHover(QPointF pos);
    void clearHover();
    void onPixelsChanged(int layer, int frame, const QRect& rect);
    void applyZoom(int newZoom, QPointF anchor);
    void fitIfPending();
    QSize spriteSize() const;
    QRect hoverWidgetRect() const;
    const QImage& composite();

    Document* doc_ = nullptr;
    ViewTransform view_;
    Tool tool_ = Tool::Pencil;
    QRgb primary_ = qRgba(0, 0, 0, 255);
    QRgb secondary_ = qRgba(255, 255, 255, 255);
    int layer_ = 0;
    int frame_ = 0;
    bool gridVisible_ = true;
    bool fitPending_ = false;

    QImage composite_;
    bool compositeDirty_ = true;

    std::unique_ptr<StrokeSession> stroke_;
    Qt::MouseButton strokeButton_ = Qt::NoButton;

    int wheelAccum_ = 0; // deltas da roda ainda abaixo de um passo (120)

    bool spaceHeld_ = false;
    bool panning_ = false;
    Qt::MouseButton panButton_ = Qt::NoButton;
    QPointF panStart_;
    QPointF panOffsetStart_;

    bool hoverInside_ = false;
    bool hasHover_ = false;
    QPoint hoverPixel_;
};
