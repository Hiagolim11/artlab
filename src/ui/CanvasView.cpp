#include "CanvasView.h"

#include "Composite.h"
#include "Document.h"
#include "Sprite.h"
#include "StrokeSession.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTabletEvent>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {
const QColor kBackground(0x20, 0x20, 0x20);
const QColor kCheckerLight(0x46, 0x42, 0x4c);
const QColor kCheckerDark(0x3c, 0x38, 0x42);
const QColor kGrid(0, 0, 0, 70);
constexpr int kCheckerCell = 8;
constexpr int kGridMinZoom = 8;
constexpr int kWheelStep = 120; // um "clique" da roda (QWheelEvent::DefaultDeltasPerStep)

QBrush checkerBrush()
{
    QPixmap tile(kCheckerCell * 2, kCheckerCell * 2);
    tile.fill(kCheckerLight);
    QPainter p(&tile);
    p.fillRect(kCheckerCell, 0, kCheckerCell, kCheckerCell, kCheckerDark);
    p.fillRect(0, kCheckerCell, kCheckerCell, kCheckerCell, kCheckerDark);
    return QBrush(tile);
}
} // namespace

CanvasView::CanvasView(QWidget* parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setCursor(Qt::CrossCursor);
}

CanvasView::~CanvasView()
{
    endStroke();
}

void CanvasView::setDocument(Document* doc)
{
    endStroke();
    panning_ = false;
    if (doc_)
        disconnect(doc_, nullptr, this, nullptr);
    doc_ = doc;
    layer_ = 0;
    frame_ = 0;
    composite_ = QImage();
    compositeDirty_ = true;
    clearHover();
    if (doc_)
        connect(doc_, &Document::pixelsChanged, this, &CanvasView::onPixelsChanged);

    fitPending_ = doc_ != nullptr;
    if (isVisible())
        fitIfPending();
    update();
}

void CanvasView::setColors(QRgb primary, QRgb secondary)
{
    primary_ = primary;
    secondary_ = secondary;
}

void CanvasView::setCurrentLayer(int l)
{
    endStroke();
    layer_ = l;
}

void CanvasView::setCurrentFrame(int f)
{
    if (f == frame_)
        return;
    endStroke();
    frame_ = f;
    compositeDirty_ = true;
    update();
}

void CanvasView::setGridVisible(bool on)
{
    if (on == gridVisible_)
        return;
    gridVisible_ = on;
    update();
}

QSize CanvasView::spriteSize() const
{
    return doc_ ? QSize(doc_->sprite().width(), doc_->sprite().height()) : QSize();
}

void CanvasView::fitIfPending()
{
    if (!fitPending_ || !doc_ || width() <= 0 || height() <= 0)
        return;
    fitPending_ = false;
    zoomToFit();
}

void CanvasView::zoomToFit()
{
    if (!doc_)
        return;
    const int before = view_.zoom();
    view_.fit(spriteSize(), size());
    if (view_.zoom() != before)
        emit zoomChanged(view_.zoom());
    update();
}

void CanvasView::zoomTo100()
{
    if (!doc_)
        return;
    const int before = view_.zoom();
    view_.setZoom(1);
    view_.center(spriteSize(), size());
    if (view_.zoom() != before)
        emit zoomChanged(view_.zoom());
    update();
}

void CanvasView::zoomIn()
{
    applyZoom(view_.stepZoom(+1), QPointF(width() / 2.0, height() / 2.0));
}

void CanvasView::zoomOut()
{
    applyZoom(view_.stepZoom(-1), QPointF(width() / 2.0, height() / 2.0));
}

void CanvasView::applyZoom(int newZoom, QPointF anchor)
{
    if (newZoom == view_.zoom())
        return;
    view_.zoomAt(anchor, newZoom);
    emit zoomChanged(view_.zoom());
    update();
}

const QImage& CanvasView::composite()
{
    if (compositeDirty_ || composite_.isNull()) {
        composite_ = compositeFrame(doc_->sprite(), frame_);
        compositeDirty_ = false;
    }
    return composite_;
}

void CanvasView::onPixelsChanged(int /*layer*/, int frame, const QRect& rect)
{
    if (frame != frame_)
        return;
    compositeDirty_ = true;
    update(view_.pixelRectToWidget(rect).toAlignedRect().adjusted(-1, -1, 1, 1));
}

QRect CanvasView::hoverWidgetRect() const
{
    return view_.pixelRectToWidget(QRect(hoverPixel_, QSize(1, 1))).toAlignedRect().adjusted(-2, -2, 2, 2);
}

void CanvasView::paintEvent(QPaintEvent* ev)
{
    QPainter p(this);
    const QRect dirty = ev->rect();
    p.fillRect(dirty, kBackground);
    if (!doc_)
        return;

    const QSize sprite = spriteSize();
    const QRectF spriteRect = view_.pixelRectToWidget(QRect(QPoint(0, 0), sprite));
    const QRectF visible = spriteRect.intersected(QRectF(dirty));
    if (!visible.isEmpty()) {
        // Xadrez em espaço de tela: não muda de tamanho com o zoom.
        p.setBrushOrigin(0, 0);
        p.fillRect(visible, checkerBrush());

        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawImage(spriteRect, composite(), QRectF(QPointF(0, 0), QSizeF(sprite)));

        const int z = view_.zoom();
        if (gridVisible_ && z >= kGridMinZoom) {
            const QPointF o = view_.offset();
            const QPoint first = view_.widgetToPixel(visible.topLeft());
            const QPoint last = view_.widgetToPixel(visible.bottomRight());
            const int x0 = std::max(first.x(), 1), x1 = std::min(last.x() + 1, sprite.width() - 1);
            const int y0 = std::max(first.y(), 1), y1 = std::min(last.y() + 1, sprite.height() - 1);
            p.setPen(QPen(kGrid, 0));
            for (int x = x0; x <= x1; ++x) {
                const qreal wx = std::floor(o.x() + x * z);
                p.drawLine(QPointF(wx, spriteRect.top()), QPointF(wx, spriteRect.bottom() - 1));
            }
            for (int y = y0; y <= y1; ++y) {
                const qreal wy = std::floor(o.y() + y * z);
                p.drawLine(QPointF(spriteRect.left(), wy), QPointF(spriteRect.right() - 1, wy));
            }
        }
    }

    if (hasHover_ && hoverInside_ && !panning_) {
        const QRect r = view_.pixelRectToWidget(QRect(hoverPixel_, QSize(1, 1))).toAlignedRect();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::black, 0));
        p.drawRect(r.adjusted(-1, -1, 0, 0));
        p.setPen(QPen(Qt::white, 0));
        p.drawRect(r.adjusted(0, 0, -1, -1));
    }
}

void CanvasView::resizeEvent(QResizeEvent* ev)
{
    QWidget::resizeEvent(ev);
    if (isVisible())
        fitIfPending();
}

void CanvasView::showEvent(QShowEvent* ev)
{
    QWidget::showEvent(ev);
    fitIfPending();
}

void CanvasView::updateHover(QPointF pos)
{
    const QPoint pixel = view_.widgetToPixel(pos);
    const bool inside = doc_ && QRect(QPoint(0, 0), spriteSize()).contains(pixel);
    if (hasHover_ && pixel == hoverPixel_ && inside == hoverInside_)
        return;
    if (hasHover_)
        update(hoverWidgetRect());
    hasHover_ = true;
    hoverPixel_ = pixel;
    hoverInside_ = inside;
    update(hoverWidgetRect());
    emit hoverPixelChanged(pixel, inside);
}

void CanvasView::clearHover()
{
    if (!hasHover_)
        return;
    update(hoverWidgetRect());
    hasHover_ = false;
    hoverInside_ = false;
}

void CanvasView::pressAt(QPointF pos, Qt::MouseButton button)
{
    if (stroke_ || panning_)
        return;
    if (button == Qt::MiddleButton || (button == Qt::LeftButton && spaceHeld_)) {
        panning_ = true;
        panButton_ = button;
        panStart_ = pos;
        panOffsetStart_ = view_.offset();
        setCursor(Qt::ClosedHandCursor);
        update();
        return;
    }
    if (!doc_ || (button != Qt::LeftButton && button != Qt::RightButton))
        return;

    const QRgb color = button == Qt::RightButton ? secondary_ : primary_;
    const auto mode = tool_ == Tool::Eraser ? StrokeSession::Mode::Erase : StrokeSession::Mode::Paint;
    auto stroke = std::make_unique<StrokeSession>(*doc_, layer_, frame_, color, mode);
    if (!stroke->isActive())
        return;
    stroke_ = std::move(stroke);
    strokeButton_ = button;
    stroke_->addPoint(view_.widgetToPixel(pos));
}

void CanvasView::moveTo(QPointF pos)
{
    if (panning_) {
        view_.setOffset(panOffsetStart_ + (pos - panStart_));
        update();
        return;
    }
    updateHover(pos);
    if (stroke_)
        stroke_->addPoint(view_.widgetToPixel(pos));
}

void CanvasView::releaseButton(Qt::MouseButton button)
{
    if (panning_ && button == panButton_) {
        panning_ = false;
        panButton_ = Qt::NoButton;
        setCursor(spaceHeld_ ? Qt::OpenHandCursor : Qt::CrossCursor);
        update();
        return;
    }
    if (stroke_ && button == strokeButton_)
        endStroke();
}

void CanvasView::endStroke()
{
    if (!stroke_)
        return;
    stroke_->finish();
    stroke_.reset();
    strokeButton_ = Qt::NoButton;
}

void CanvasView::mousePressEvent(QMouseEvent* ev)
{
    updateHover(ev->position());
    pressAt(ev->position(), ev->button());
    ev->accept();
}

void CanvasView::mouseMoveEvent(QMouseEvent* ev)
{
    moveTo(ev->position());
    ev->accept();
}

void CanvasView::mouseReleaseEvent(QMouseEvent* ev)
{
    // O Qt mantém o mouse capturado durante o arrasto, então soltar fora do
    // widget também chega aqui e encerra o traço.
    releaseButton(ev->button());
    ev->accept();
}

void CanvasView::wheelEvent(QWheelEvent* ev)
{
    // Touchpads mandam muitos deltas pequenos: acumula e dá um passo a cada 120.
    const int dy = ev->angleDelta().y();
    if (dy == 0) {
        ev->accept();
        return;
    }
    if ((dy > 0) != (wheelAccum_ > 0))
        wheelAccum_ = 0; // mudou de direção
    wheelAccum_ += dy;
    while (std::abs(wheelAccum_) >= kWheelStep) {
        const int direction = wheelAccum_ > 0 ? +1 : -1;
        wheelAccum_ -= direction * kWheelStep;
        applyZoom(view_.stepZoom(direction), ev->position());
    }
    ev->accept();
}

void CanvasView::tabletEvent(QTabletEvent* ev)
{
    // A caneta age como o botão esquerdo; aceitar impede o mouse sintético duplicado.
    switch (ev->type()) {
    case QEvent::TabletPress:
        updateHover(ev->position());
        pressAt(ev->position(), Qt::LeftButton);
        break;
    case QEvent::TabletMove:
        moveTo(ev->position());
        break;
    case QEvent::TabletRelease:
        releaseButton(Qt::LeftButton);
        break;
    default:
        QWidget::tabletEvent(ev);
        return;
    }
    ev->accept();
}

void CanvasView::keyPressEvent(QKeyEvent* ev)
{
    if (ev->key() == Qt::Key_Space) {
        if (!ev->isAutoRepeat() && !spaceHeld_) {
            spaceHeld_ = true;
            if (!panning_)
                setCursor(Qt::OpenHandCursor);
        }
        ev->accept();
        return;
    }
    QWidget::keyPressEvent(ev);
}

void CanvasView::keyReleaseEvent(QKeyEvent* ev)
{
    if (ev->key() == Qt::Key_Space) {
        if (!ev->isAutoRepeat()) {
            spaceHeld_ = false;
            if (!panning_)
                setCursor(Qt::CrossCursor);
        }
        ev->accept();
        return;
    }
    QWidget::keyReleaseEvent(ev);
}

void CanvasView::leaveEvent(QEvent* ev)
{
    if (!stroke_ && !panning_)
        clearHover();
    QWidget::leaveEvent(ev);
}

void CanvasView::focusOutEvent(QFocusEvent* ev)
{
    spaceHeld_ = false;
    if (!panning_)
        setCursor(Qt::CrossCursor);
    QWidget::focusOutEvent(ev);
}
