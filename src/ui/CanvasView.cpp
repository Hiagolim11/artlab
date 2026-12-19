#include "CanvasView.h"

#include "Composite.h"
#include "Document.h"
#include "FloatingSelection.h"
#include "FloodFill.h"
#include "PaletteVariants.h"
#include "Gradient.h"
#include "Reference.h"
#include "ShapeAlgorithms.h"
#include "ShapeSession.h"
#include "Sprite.h"
#include "StrokeSession.h"
#include "TilemapOps.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTabletEvent>
#include <QTouchEvent>
#include <QWheelEvent>

#include <QSet>

#include <algorithm>
#include <cmath>

namespace {
const QColor kCheckerLight(0x46, 0x42, 0x4c);
const QColor kCheckerDark(0x3c, 0x38, 0x42);
const QColor kGrid(0, 0, 0, 70);
const QColor kCustomGrid(92, 200, 255, 110);
const QColor kTileGrid(255, 196, 80, 150); // grade das peças na camada de tilemap atual
const QColor kSymmetryAxis(0x5c, 0xc8, 0xff);
constexpr int kCustomGridMinCell = 4; // em pixels de tela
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

bool isDrawingTool(Tool t)
{
    switch (t) {
    case Tool::Pencil:
    case Tool::Eraser:
    case Tool::Bucket:
    case Tool::Gradient:
    case Tool::Line:
    case Tool::Rectangle:
    case Tool::Ellipse:
        return true;
    default:
        return false;
    }
}

// Contorno da união das células (em pixels do sprite): preto por fora, branco por dentro.
void drawCellsOutline(QPainter& p, const ViewTransform& view, const QSet<QPoint>& cells)
{
    QList<QLine> black;
    QList<QLine> white;
    for (const QPoint& c : cells) {
        const QRect r = view.pixelRectToWidget(QRect(c, QSize(1, 1))).toAlignedRect().adjusted(0, 0, -1, -1);
        if (!cells.contains(c + QPoint(0, -1))) {
            white.append(QLine(r.left(), r.top(), r.right(), r.top()));
            black.append(QLine(r.left() - 1, r.top() - 1, r.right() + 1, r.top() - 1));
        }
        if (!cells.contains(c + QPoint(0, 1))) {
            white.append(QLine(r.left(), r.bottom(), r.right(), r.bottom()));
            black.append(QLine(r.left() - 1, r.bottom() + 1, r.right() + 1, r.bottom() + 1));
        }
        if (!cells.contains(c + QPoint(-1, 0))) {
            white.append(QLine(r.left(), r.top(), r.left(), r.bottom()));
            black.append(QLine(r.left() - 1, r.top() - 1, r.left() - 1, r.bottom() + 1));
        }
        if (!cells.contains(c + QPoint(1, 0))) {
            white.append(QLine(r.right(), r.top(), r.right(), r.bottom()));
            black.append(QLine(r.right() + 1, r.top() - 1, r.right() + 1, r.bottom() + 1));
        }
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(Qt::black, 0));
    p.drawLines(black);
    p.setPen(QPen(Qt::white, 0));
    p.drawLines(white);
}
} // namespace

CanvasView::CanvasView(QWidget* parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_AcceptTouchEvents);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setCursor(Qt::CrossCursor);
}

CanvasView::~CanvasView()
{
    endDrag();
    floating_.reset(); // confirma o conteúdo solto
}

void CanvasView::setDocument(Document* doc)
{
    endDrag();
    commitFloating();
    panning_ = false;
    if (doc_)
        disconnect(doc_, nullptr, this, nullptr);
    doc_ = doc;
    layer_ = 0;
    frame_ = 0;
    composite_ = QImage();
    compositeDirty_ = true;
    invalidateOnion();
    clearHover();
    if (doc_) {
        connect(doc_, &Document::pixelsChanged, this, &CanvasView::onPixelsChanged);
        connect(doc_, &Document::layersChanged, this, &CanvasView::onLayersChanged);
        connect(doc_, &Document::framesChanged, this, &CanvasView::onFramesChanged);
        connect(doc_, &Document::sizeChanged, this, &CanvasView::onSizeChanged);
        connect(doc_, &Document::onionChanged, this, [this] {
            invalidateOnion();
            update();
        });
        connect(doc_, &Document::structureAboutToChange, this, &CanvasView::finishInteraction);
        connect(doc_, &Document::selectionChanged, this, [this] { update(); });
    }

    fitPending_ = doc_ != nullptr;
    if (isVisible())
        fitIfPending();
    update();
}

void CanvasView::setTool(Tool t)
{
    if (t == tool_)
        return;
    endDrag();
    if (t != Tool::Select && t != Tool::Move)
        commitFloating();
    tool_ = t;
    updateCursor();
    update();
    emit toolChanged(t);
}

void CanvasView::setToolOptions(const ToolOptions& o)
{
    if (o == options_)
        return;
    options_ = o;
    update();
}

void CanvasView::setColors(QRgb primary, QRgb secondary)
{
    primary_ = primary;
    secondary_ = secondary;
}

void CanvasView::setCurrentLayer(int l)
{
    endDrag();
    commitFloating();
    layer_ = l;
}

void CanvasView::setCurrentFrame(int f)
{
    if (f == frame_)
        return;
    endDrag();
    commitFloating();
    frame_ = f;
    compositeDirty_ = true;
    invalidateOnion();
    update();
}

void CanvasView::setGridVisible(bool on)
{
    if (on == gridVisible_)
        return;
    gridVisible_ = on;
    update();
}

void CanvasView::setSlicesVisible(bool on)
{
    if (on == slicesVisible_)
        return;
    slicesVisible_ = on;
    update();
}

void CanvasView::setPaletteVariant(int index)
{
    if (index == paletteVariant_)
        return;
    paletteVariant_ = index;
    variantComposite_ = QImage();
    update();
}

const PaletteVariant* CanvasView::activeVariant() const
{
    if (!doc_ || paletteVariant_ < 0 || paletteVariant_ >= int(doc_->sprite().paletteVariants().size()))
        return nullptr;
    return &doc_->sprite().paletteVariants()[size_t(paletteVariant_)];
}

void CanvasView::setCustomGrid(int cell)
{
    cell = std::max(cell, 0);
    if (cell == customGrid_)
        return;
    customGrid_ = cell;
    update();
}

void CanvasView::commitFloating()
{
    if (!floating_)
        return;
    if (drag_ == Drag::MoveFloating)
        drag_ = Drag::Ignore;
    auto f = std::move(floating_);
    f->commit();
    f.reset();
    update();
    emit floatingChanged(false);
}

void CanvasView::cancelFloating()
{
    if (!floating_)
        return;
    if (drag_ == Drag::MoveFloating)
        drag_ = Drag::Ignore;
    auto f = std::move(floating_);
    f->cancel();
    f.reset();
    update();
    emit floatingChanged(false);
}

void CanvasView::finishInteraction()
{
    endDrag();
    commitFloating();
}

void CanvasView::cancelInteraction()
{
    if (stroke_) {
        stroke_->cancel();
        stroke_.reset();
    }
    if (tilemap_) {
        tilemap_->cancel();
        tilemap_.reset();
    }
    if (shape_) {
        shape_->cancel();
        shape_.reset();
    }
    if (gradient_) {
        gradient_->cancel();
        gradient_.reset();
    }
    if (drag_ == Drag::SelectRect && doc_)
        doc_->setSelection(selectionBefore_);
    lassoPoints_.clear();
    if (drag_ == Drag::MoveFloating && floating_)
        floating_->moveTo(floatStart_);
    drag_ = Drag::None;
    dragButton_ = Qt::NoButton;
    update();
}

void CanvasView::setPenOnly(bool on)
{
    gestures_.setPenOnly(on);
}

void CanvasView::pasteImage(const QImage& image)
{
    if (!doc_ || image.isNull())
        return;
    finishInteraction();
    const QRect sel = doc_->selection().boundingRect();
    floating_ = FloatingSelection::paste(*doc_, layer_, frame_, image, sel.isEmpty() ? QPoint(0, 0) : sel.topLeft());
    if (!floating_)
        return;
    emit floatingChanged(true);
    if (tool_ != Tool::Move) {
        tool_ = Tool::Move;
        updateCursor();
        emit toolChanged(tool_);
    }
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
    fitted_ = true;
    fitZoom_ = view_.zoom();
    fitOffset_ = view_.offset();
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
        variantComposite_ = QImage();
    }
    const PaletteVariant* variant = activeVariant();
    if (!variant)
        return composite_;
    if (variantComposite_.isNull())
        variantComposite_ = applyPaletteVariant(composite_, *variant);
    return variantComposite_;
}

const QList<QImage>& CanvasView::onionImages()
{
    if (onionDirty_) {
        onionImages_.clear();
        onionFrames_ = onionFrames(doc_->sprite().onion(), frame_, doc_->sprite().frameCount());
        for (const OnionFrame& of : onionFrames_)
            onionImages_.append(onionSilhouette(compositeFrame(doc_->sprite(), of.frame), of.tint));
        onionDirty_ = false;
    }
    return onionImages_;
}

void CanvasView::invalidateOnion()
{
    onionDirty_ = true;
    onionFrames_.clear();
    onionImages_.clear();
}

void CanvasView::onPixelsChanged(int /*layer*/, int frame, const QRect& rect)
{
    if (frame != frame_) {
        const bool inOnion = std::any_of(onionFrames_.cbegin(), onionFrames_.cend(),
                                         [frame](const OnionFrame& of) { return of.frame == frame; });
        if (inOnion) {
            invalidateOnion();
            update(view_.pixelRectToWidget(rect).toAlignedRect().adjusted(-1, -1, 1, 1));
        }
        return;
    }
    // Recompõe só a área alterada; o composto inteiro só quando ainda não existe.
    if (!compositeDirty_ && !composite_.isNull()) {
        compositeRegion(composite_, doc_->sprite(), frame_, rect);
        const PaletteVariant* variant = activeVariant();
        if (!variant) {
            variantComposite_ = QImage();
        } else if (!variantComposite_.isNull()) {
            const QRect area = rect & composite_.rect();
            QPainter p(&variantComposite_);
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.drawImage(area.topLeft(), applyPaletteVariant(composite_.copy(area), *variant));
        }
    }
    updatePixels(rect);
}

void CanvasView::clampIndices()
{
    layer_ = std::clamp(layer_, 0, doc_->sprite().layerCount() - 1);
    frame_ = std::clamp(frame_, 0, doc_->sprite().frameCount() - 1);
    compositeDirty_ = true;
    invalidateOnion();
    update();
}

void CanvasView::onLayersChanged()
{
    clampIndices();
}

void CanvasView::onFramesChanged()
{
    clampIndices();
}

// Tamanho da tela ou Redimensionar (e o desfazer deles): composto do tamanho novo e vista ajustada.
void CanvasView::onSizeChanged()
{
    composite_ = QImage();
    compositeDirty_ = true;
    invalidateOnion();
    clearHover();
    zoomToFit();
    update();
}

bool CanvasView::showsBrushFootprint() const
{
    return tool_ == Tool::Pencil || tool_ == Tool::Eraser;
}

void CanvasView::setTiled(bool on)
{
    if (tiled_ == on)
        return;
    tiled_ = on;
    update();
}

QRectF CanvasView::drawingRect() const
{
    if (!doc_)
        return QRectF();
    const QSize s = spriteSize();
    const QRect area = tiled_ ? QRect(-s.width(), -s.height(), 3 * s.width(), 3 * s.height()) : QRect(QPoint(0, 0), s);
    return view_.pixelRectToWidget(area);
}

QPoint CanvasView::toolPixel(QPoint p) const
{
    return tiled_ && doc_ ? wrapPixel(p, spriteSize()) : p;
}

void CanvasView::updatePixels(const QRect& r)
{
    if (!tiled_) {
        update(view_.pixelRectToWidget(r).toAlignedRect().adjusted(-1, -1, 1, 1));
        return;
    }
    const QSize s = spriteSize();
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            update(view_.pixelRectToWidget(r.translated(dx * s.width(), dy * s.height()))
                       .toAlignedRect()
                       .adjusted(-1, -1, 1, 1));
}

QRect CanvasView::hoverWidgetRect() const
{
    const BrushOptions& b = options_.brush;
    const int n = !showsBrushFootprint()                                  ? 1
                  : b.shape == BrushShape::Custom && !b.image.isNull() ? std::max(b.image.width(), b.image.height())
                                                                       : b.size;
    const QRect pixels(hoverPixel_ - QPoint(n, n), QSize(2 * n + 1, 2 * n + 1));
    return view_.pixelRectToWidget(pixels).toAlignedRect().adjusted(-2, -2, 2, 2);
}

void CanvasView::setTheme(const Theme& theme)
{
    backdrop_.setTheme(theme);
    update();
}

void CanvasView::setEffectsLevel(EffectsLevel level)
{
    backdrop_.setLevel(level);
    update();
}

void CanvasView::advanceEffects(double seconds)
{
    effectsTime_ = seconds;
    if (!backdrop_.animates())
        return;
    QRegion outside(rect());
    if (doc_)
        outside -= drawingRect().toAlignedRect();
    if (!outside.isEmpty())
        update(outside);
}

void CanvasView::paintEvent(QPaintEvent* ev)
{
    QPainter p(this);
    const QRegion region = ev->region();
    const QSize sprite = spriteSize();
    const QRectF spriteRect = doc_ ? view_.pixelRectToWidget(QRect(QPoint(0, 0), sprite)) : QRectF();
    // Fundo e efeitos só fora do sprite (dos 3×3 no modo ladrilho); o recorte do sistema limita à região pedida.
    backdrop_.paint(p, rect(), drawingRect(), effectsTime_);
    if (!doc_)
        return;

    if (tiled_) {
        // Vizinhos: só xadrez e o quadro composto, sem onion skin, grade nem eixos.
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.setBrushOrigin(0, 0);
        const QRectF source(QPointF(0, 0), QSizeF(sprite));
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0)
                    continue;
                const QRectF tile = spriteRect.translated(dx * spriteRect.width(), dy * spriteRect.height());
                if (!region.intersects(tile.toAlignedRect()))
                    continue;
                p.fillRect(tile, checkerBrush());
                p.drawImage(tile, composite(), source);
            }
        }
    }

    // Um tick dos efeitos não toca o sprite: nada de recompor a imagem.
    const QRectF visible = region.intersects(spriteRect.toAlignedRect())
                               ? spriteRect.intersected(QRectF(region.boundingRect()))
                               : QRectF();
    const int z = view_.zoom();
    const QPointF o = view_.offset();
    if (!visible.isEmpty()) {
        // Xadrez em espaço de tela: não muda de tamanho com o zoom.
        p.setBrushOrigin(0, 0);
        p.fillRect(visible, checkerBrush());
        QHash<qint64, QImage> usedReferences;
        drawReferences(p, spriteRect, true, usedReferences);

        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        const QRectF source(QPointF(0, 0), QSizeF(sprite));
        const QList<QImage>& onion = onionImages();
        for (qsizetype i = 0; i < onion.size(); ++i) {
            p.setOpacity(onionFrames_.at(i).opacityPercent / 100.0);
            p.drawImage(spriteRect, onion.at(i), source);
        }
        p.setOpacity(1.0);
        p.drawImage(spriteRect, composite(), source);
        drawReferences(p, spriteRect, false, usedReferences);
        referenceCache_ = std::move(usedReferences);

        const QPoint first = view_.widgetToPixel(visible.topLeft());
        const QPoint last = view_.widgetToPixel(visible.bottomRight());
        auto drawGrid = [&](QSize step, const QColor& color) {
            const int x0 = std::max((first.x() / step.width()) * step.width(), step.width());
            const int x1 = std::min(last.x() + 1, sprite.width() - 1);
            const int y0 = std::max((first.y() / step.height()) * step.height(), step.height());
            const int y1 = std::min(last.y() + 1, sprite.height() - 1);
            p.setPen(QPen(color, 0));
            for (int x = x0; x <= x1; x += step.width()) {
                const qreal wx = std::floor(o.x() + x * z);
                p.drawLine(QPointF(wx, spriteRect.top()), QPointF(wx, spriteRect.bottom() - 1));
            }
            for (int y = y0; y <= y1; y += step.height()) {
                const qreal wy = std::floor(o.y() + y * z);
                p.drawLine(QPointF(spriteRect.left(), wy), QPointF(spriteRect.right() - 1, wy));
            }
        };
        if (gridVisible_ && z >= kGridMinZoom)
            drawGrid(QSize(1, 1), kGrid);
        if (customGrid_ > 0 && customGrid_ * z >= kCustomGridMinCell)
            drawGrid(QSize(customGrid_, customGrid_), kCustomGrid);
        const Sprite& s = doc_->sprite();
        const QSize tile = s.tileset().tileSize;
        if (layer_ >= 0 && layer_ < s.layerCount() && s.layer(layer_).isTilemap()
            && std::min(tile.width(), tile.height()) * z >= kCustomGridMinCell)
            drawGrid(tile, kTileGrid);
    }

    // Eixos de espelhamento.
    if (options_.symmetry.horizontal || options_.symmetry.vertical) {
        QPen axis(kSymmetryAxis, 0, Qt::DashLine);
        p.setPen(axis);
        if (options_.symmetry.horizontal) {
            const int ax2 = options_.symmetry.axisX2 < 0 ? sprite.width() : options_.symmetry.axisX2;
            const qreal wx = std::floor(o.x() + ax2 * z / 2.0);
            p.drawLine(QPointF(wx, spriteRect.top()), QPointF(wx, spriteRect.bottom() - 1));
        }
        if (options_.symmetry.vertical) {
            const int ay2 = options_.symmetry.axisY2 < 0 ? sprite.height() : options_.symmetry.axisY2;
            const qreal wy = std::floor(o.y() + ay2 * z / 2.0);
            p.drawLine(QPointF(spriteRect.left(), wy), QPointF(spriteRect.right() - 1, wy));
        }
    }

    if (slicesVisible_)
        drawSlices(p);

    // Seleção (qualquer formato): tracejado preto sobre linha branca, por dentro dos pixels.
    const QRegion sel = doc_->selection();
    if (!sel.isEmpty()) {
        if (sel != outlineFor_) {
            outlineFor_ = sel;
            outline_ = regionOutline(sel);
        }
        const QRectF unit = view_.pixelRectToWidget(QRect(0, 0, 1, 1));
        const QTransform toWidget(unit.width(), 0, 0, unit.height(), unit.left(), unit.top());
        QVector<QLineF> lines;
        lines.reserve(outline_.leading.size() + outline_.trailing.size());
        for (const QLine& l : std::as_const(outline_.leading))
            lines.append(QLineF(toWidget.map(QLineF(l))));
        for (const QLine& l : std::as_const(outline_.trailing)) {
            // Borda de baixo/direita: um pixel de tela para dentro, como no retângulo.
            const QPointF in = l.dy() == 0 ? QPointF(0, -1) : QPointF(-1, 0);
            lines.append(toWidget.map(QLineF(l)).translated(in));
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, 0));
        p.drawLines(lines);
        QPen dash(Qt::black, 0, Qt::CustomDashLine);
        dash.setDashPattern({4, 4});
        p.setPen(dash);
        p.drawLines(lines);
    }

    // Laço em andamento.
    if (lassoPoints_.size() >= 2) {
        QPolygonF poly;
        for (const QPoint& pt : std::as_const(lassoPoints_))
            poly << view_.pixelRectToWidget(QRect(pt, QSize(1, 1))).center();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, 0));
        p.drawPolyline(poly);
        QPen dash(Qt::black, 0, Qt::CustomDashLine);
        dash.setDashPattern({4, 4});
        p.setPen(dash);
        p.drawPolyline(poly);
    }

    if (hasHover_ && hoverInside_ && !panning_) {
        QSet<QPoint> cells;
        if (showsBrushFootprint()) {
            for (const QPoint& d : brushFootprint(options_.brush))
                cells.insert(hoverPixel_ + d);
        } else {
            cells.insert(hoverPixel_);
        }
        drawCellsOutline(p, view_, cells);
    }
}

void CanvasView::resizeEvent(QResizeEvent* ev)
{
    QWidget::resizeEvent(ev);
    if (!isVisible())
        return;
    if (fitPending_)
        fitIfPending();
    else if (fitted_ && doc_ && view_.zoom() == fitZoom_ && view_.offset() == fitOffset_)
        zoomToFit(); // a vista ainda é a do último ajuste: acompanha o novo tamanho
}

void CanvasView::showEvent(QShowEvent* ev)
{
    QWidget::showEvent(ev);
    fitIfPending();
}

void CanvasView::updateHover(QPointF pos)
{
    const QPoint pixel = view_.widgetToPixel(pos);
    const QSize s = spriteSize();
    const QRect area = tiled_ ? QRect(-s.width(), -s.height(), 3 * s.width(), 3 * s.height()) : QRect(QPoint(0, 0), s);
    const bool inside = doc_ && area.contains(pixel);
    if (hasHover_ && pixel == hoverPixel_ && inside == hoverInside_)
        return;
    if (hasHover_)
        update(hoverWidgetRect());
    hasHover_ = true;
    hoverPixel_ = pixel;
    hoverInside_ = inside;
    update(hoverWidgetRect());
    emit hoverPixelChanged(inside ? toolPixel(pixel) : pixel, inside);
}

void CanvasView::clearHover()
{
    if (!hasHover_)
        return;
    update(hoverWidgetRect());
    hasHover_ = false;
    hoverInside_ = false;
}

void CanvasView::updateCursor()
{
    if (panning_)
        setCursor(Qt::ClosedHandCursor);
    else if (spaceHeld_)
        setCursor(Qt::OpenHandCursor);
    else if (tool_ == Tool::Move)
        setCursor(Qt::SizeAllCursor);
    else
        setCursor(Qt::CrossCursor);
}

void CanvasView::pick(QPoint pixel, bool primary)
{
    const QPoint target = toolPixel(pixel);
    const auto c = colorAt(doc_->sprite(), frame_, target);
    if (!c)
        return;
    // Onde o sprite está vazio, a cor vem da referência (do centro do pixel).
    if (qAlpha(*c) == 0)
        if (const auto ref = referenceColorAt(doc_->sprite(), QPointF(target) + QPointF(0.5, 0.5))) {
            emit colorPicked(*ref, primary);
            return;
        }
    emit colorPicked(*c, primary);
}

// Contorno na cor da slice (borda de baixo/direita um pixel de tela para dentro, como a seleção), linhas do centro
// 9-slice tracejadas, pivô em cruz (11 px de tela) com sombra preta e o nome em cima quando a slice tem ao menos
// 24 px na tela.
void CanvasView::drawSlices(QPainter& p)
{
    const int z = view_.zoom();
    const QPointF o = view_.offset();
    const auto wx = [&](int x) { return std::floor(o.x() + x * z); };
    const auto wy = [&](int y) { return std::floor(o.y() + y * z); };
    const QFontMetrics metrics(p.font());
    p.setBrush(Qt::NoBrush);
    for (const SpriteSlice& slice : doc_->sprite().slices()) {
        const QRect& b = slice.bounds;
        const QColor color = QColor::fromRgb(slice.color);
        const qreal left = wx(b.left());
        const qreal top = wy(b.top());
        const qreal right = wx(b.left() + b.width()) - 1;
        const qreal bottom = wy(b.top() + b.height()) - 1;
        p.setPen(QPen(color, 0));
        p.drawRect(QRectF(QPointF(left, top), QPointF(right, bottom)));
        if (slice.center) {
            QPen dash(color, 0, Qt::CustomDashLine);
            dash.setDashPattern({3, 2});
            p.setPen(dash);
            const QRect c = slice.center->translated(b.topLeft());
            for (const int x : {c.left(), c.left() + c.width()})
                p.drawLine(QPointF(wx(x), top), QPointF(wx(x), bottom));
            for (const int y : {c.top(), c.top() + c.height()})
                p.drawLine(QPointF(left, wy(y)), QPointF(right, wy(y)));
        }
        if (slice.pivot) {
            const QPointF at(wx(b.left() + slice.pivot->x()), wy(b.top() + slice.pivot->y()));
            const QLineF across(at - QPointF(5, 0), at + QPointF(5, 0));
            const QLineF down(at - QPointF(0, 5), at + QPointF(0, 5));
            p.setPen(QPen(Qt::black, 3));
            p.drawLine(across);
            p.drawLine(down);
            p.setPen(QPen(color, 0));
            p.drawLine(across);
            p.drawLine(down);
        }
        if (right - left + 1 >= 24 && !slice.name.isEmpty()) {
            p.setPen(color);
            const qreal baseline = top >= metrics.height() ? top - metrics.descent() - 1 : top + metrics.ascent() + 1;
            p.drawText(QPointF(left + 2, baseline), metrics.elidedText(slice.name, Qt::ElideRight, int(right - left)));
        }
    }
}

void CanvasView::drawReferences(QPainter& p, const QRectF& spriteRect, bool behind, QHash<qint64, QImage>& used)
{
    const Sprite& s = doc_->sprite();
    const qreal scale = spriteRect.width() / std::max(1, s.width());
    p.save();
    p.setClipRect(spriteRect, Qt::IntersectClip);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    for (int l = 0; l < s.layerCount(); ++l) {
        const LayerInfo& info = s.layer(l);
        if (!info.isReference() || !s.layerShown(l) || info.opacityPercent <= 0 || referenceBehind(s, l) != behind)
            continue;
        const QImage& image = info.referenceImage;
        const QRectF r = referenceRect(image.size(), s.size());
        const QRectF target(spriteRect.topLeft() + r.topLeft() * scale, r.size() * scale);
        const QSize screenSize = target.size().toSize();
        p.setOpacity(info.opacityPercent / 100.0);
        if (screenSize.width() < image.width() && !screenSize.isEmpty()) {
            // Reduzir na hora a cada repintura pesa e serrilha: guarda a versão já reduzida para este zoom.
            QImage scaled = referenceCache_.value(image.cacheKey());
            if (scaled.size() != screenSize)
                scaled = image.scaled(screenSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            used.insert(image.cacheKey(), scaled);
            p.drawImage(target, scaled);
        } else {
            p.drawImage(target, image);
        }
    }
    p.restore();
}

bool CanvasView::liftFloating()
{
    if (floating_)
        return true;
    floating_ = FloatingSelection::lift(*doc_, layer_, frame_);
    if (!floating_)
        return false;
    emit floatingChanged(true);
    return true;
}

void CanvasView::pressAt(QPointF pos, Qt::MouseButton button, Qt::KeyboardModifiers mods, bool eraserTip)
{
    if (drag_ != Drag::None || panning_)
        return;
    if (button == Qt::MiddleButton || (button == Qt::LeftButton && spaceHeld_)) {
        panning_ = true;
        panButton_ = button;
        panStart_ = pos;
        panOffsetStart_ = view_.offset();
        updateCursor();
        update();
        return;
    }
    if (!doc_ || (button != Qt::LeftButton && button != Qt::RightButton))
        return;

    emit interactionStarted();
    const QPoint pixel = view_.widgetToPixel(pos);
    const bool primary = button == Qt::LeftButton;
    const QRgb color = primary ? primary_ : secondary_;
    Tool tool = tool_;
    if (eraserTip && isDrawingTool(tool))
        tool = Tool::Eraser;
    else if ((mods & Qt::AltModifier) && isDrawingTool(tool))
        tool = Tool::Eyedropper;

    dragButton_ = button;
    dragStart_ = pixel;
    dragLast_ = pixel;
    selectMode_ = (mods & Qt::ShiftModifier) ? SelectionMode::Add
                  : (mods & Qt::AltModifier) ? SelectionMode::Subtract
                                             : SelectionMode::Replace;

    switch (tool) {
    case Tool::Pencil:
    case Tool::Eraser: {
        commitFloating();
        const auto mode = tool == Tool::Eraser ? StrokeSession::Mode::Erase : StrokeSession::Mode::Paint;
        StrokeOptions so{options_.brush, options_.symmetry, tiled_};
        if (tool == Tool::Pencil) { // a tinta é só do Lápis; o botão dá o sentido do sombreamento
            so.ink = options_.ink;
            so.shadeStep = primary ? -1 : 1;
        }
        auto stroke = std::make_unique<StrokeSession>(*doc_, layer_, frame_, color, mode, so);
        if (!stroke->isActive())
            return;
        stroke_ = std::move(stroke);
        drag_ = Drag::Stroke;
        stroke_->addPoint(pixel);
        return;
    }
    case Tool::Bucket:
        if (touchPress_) {
            drag_ = Drag::PendingFill; // preenche em releaseButton
            return;
        }
        commitFloating();
        fillAt(*doc_, layer_, frame_, toolPixel(pixel), color, options_.fillTolerance, options_.fillContiguous);
        drag_ = Drag::Ignore;
        return;
    case Tool::Line:
    case Tool::Rectangle:
    case Tool::Ellipse: {
        commitFloating();
        ShapeOptions so;
        so.kind = tool == Tool::Line ? ShapeKind::Line : tool == Tool::Rectangle ? ShapeKind::Rectangle : ShapeKind::Ellipse;
        so.filled = options_.shapeFilled;
        so.stroke = StrokeOptions{options_.brush, options_.symmetry, tiled_};
        auto shape = std::make_unique<ShapeSession>(*doc_, layer_, frame_, color, so);
        if (!shape->isActive())
            return;
        shape_ = std::move(shape);
        drag_ = Drag::Shape;
        shapeConstrain_ = mods & Qt::ShiftModifier;
        shape_->update(dragStart_, pixel, shapeConstrain_);
        return;
    }
    case Tool::Gradient: {
        commitFloating();
        GradientOptions go;
        go.shape = options_.gradientShape;
        go.dither = options_.gradientDither;
        go.contiguous = options_.fillContiguous;
        go.tolerance = options_.fillTolerance;
        gradientStart_ = toolPixel(pixel);
        auto gradient = std::make_unique<GradientSession>(*doc_, layer_, frame_, gradientStart_, color,
                                                          primary ? secondary_ : primary_, go);
        if (!gradient->isActive())
            return;
        gradient_ = std::move(gradient);
        drag_ = Drag::Gradient;
        shapeConstrain_ = mods & Qt::ShiftModifier;
        return;
    }
    case Tool::Eyedropper:
        drag_ = Drag::Pick;
        pick(pixel, primary);
        return;
    case Tool::Select:
        if (selectMode_ == SelectionMode::Replace && floating_ && floating_->rect().contains(pixel)) {
            drag_ = Drag::MoveFloating;
            floatStart_ = floating_->position();
        } else if (selectMode_ == SelectionMode::Replace && !floating_ && doc_->selection().contains(pixel)) {
            drag_ = Drag::PendingLift; // levanta no primeiro movimento; um clique só desmarca
        } else {
            commitFloating();
            drag_ = Drag::SelectRect;
            selectionBefore_ = doc_->selection();
            selectionMoved_ = false;
        }
        return;
    case Tool::MagicWand: {
        commitFloating();
        const QPoint seed = toolPixel(pixel);
        const QImage& cel = doc_->sprite().cel(layer_, frame_);
        const QRegion shape =
            wandRegion(cel, doc_->sprite().size(), seed, options_.fillTolerance, options_.fillContiguous);
        if (!shape.isEmpty() || selectMode_ == SelectionMode::Replace)
            doc_->setSelection(combineSelection(doc_->selection(), shape, selectMode_));
        drag_ = Drag::Ignore;
        return;
    }
    case Tool::Lasso:
        commitFloating();
        selectionBefore_ = doc_->selection();
        lassoPoints_ = {pixel};
        drag_ = Drag::Lasso;
        update();
        return;
    case Tool::Move:
        if (!liftFloating())
            return;
        drag_ = Drag::MoveFloating;
        floatStart_ = floating_->position();
        return;
    case Tool::TileBrush:
    case Tool::TerrainBrush: {
        commitFloating();
        // O traço avisa structureAboutToChange ao começar, e finishInteraction zera o arrasto: volta o botão.
        auto stroke = std::make_unique<TilemapStroke>(*doc_, layer_);
        dragButton_ = button;
        dragStart_ = pixel;
        dragLast_ = pixel;
        if (!stroke->isActive()) {
            drag_ = Drag::Ignore;
            emit tilemapToolRefused();
            return;
        }
        tilemap_ = std::move(stroke);
        tilemapTool_ = tool;
        tilemapErase_ = !primary;
        drag_ = Drag::Tilemap;
        const QSize t = doc_->sprite().tileset().tileSize;
        tilemapCell_ = QPoint(pixel.x() >= 0 ? pixel.x() / t.width() : -1, pixel.y() >= 0 ? pixel.y() / t.height() : -1);
        applyTilemapCell(tilemapCell_);
        return;
    }
    }
}

void CanvasView::tilemapTo(QPoint pixel)
{
    const QSize t = doc_->sprite().tileset().tileSize;
    auto cellOf = [t](int v, int size) { return v >= 0 ? v / size : (v + 1) / size - 1; };
    const QPoint cell(cellOf(pixel.x(), t.width()), cellOf(pixel.y(), t.height()));
    if (cell == tilemapCell_)
        return;
    // Movimento rápido pula células: passa por todas da linha entre a anterior e a atual.
    const QPoint from = tilemapCell_;
    const int steps = std::max(std::abs(cell.x() - from.x()), std::abs(cell.y() - from.y()));
    for (int i = 1; i <= steps; ++i)
        applyTilemapCell(QPoint(from.x() + int(std::lround(double(cell.x() - from.x()) * i / steps)),
                                from.y() + int(std::lround(double(cell.y() - from.y()) * i / steps))));
    tilemapCell_ = cell;
}

void CanvasView::applyTilemapCell(QPoint cell)
{
    if (!tilemap_)
        return;
    if (tilemapTool_ == Tool::TileBrush) {
        if (tilemapErase_)
            tilemap_->stampTile(cell, -1);
        else if (currentTile_ >= 0)
            tilemap_->stampTile(cell, currentTile_);
    } else if (currentTerrain_ >= 0) {
        tilemap_->paintTerrain(cell, currentTerrain_, tilemapErase_);
    }
}

void CanvasView::moveTo(QPointF pos, Qt::KeyboardModifiers /*mods*/)
{
    if (panning_) {
        view_.setOffset(panOffsetStart_ + (pos - panStart_));
        update();
        return;
    }
    updateHover(pos);
    const QPoint pixel = view_.widgetToPixel(pos);
    const bool changed = pixel != dragLast_;
    dragLast_ = pixel;
    switch (drag_) {
    case Drag::Stroke:
        stroke_->addPoint(pixel);
        break;
    case Drag::Tilemap:
        if (changed)
            tilemapTo(pixel);
        break;
    case Drag::Shape:
        if (changed)
            shape_->update(dragStart_, pixel, shapeConstrain_);
        break;
    case Drag::Gradient:
        if (changed)
            gradient_->update(gradientStart_ + (pixel - dragStart_), shapeConstrain_);
        break;
    case Drag::Pick:
        if (changed)
            pick(pixel, dragButton_ == Qt::LeftButton);
        break;
    case Drag::SelectRect:
        if (pixel != dragStart_)
            selectionMoved_ = true;
        if (selectionMoved_)
            doc_->setSelection(combineSelection(selectionBefore_, rectFromCorners(dragStart_, pixel), selectMode_));
        break;
    case Drag::Lasso:
        if (changed) {
            lassoPoints_.append(pixel);
            update();
        }
        break;
    case Drag::PendingLift:
        if (pixel == dragStart_)
            break;
        if (!liftFloating()) {
            drag_ = Drag::Ignore;
            break;
        }
        drag_ = Drag::MoveFloating;
        floatStart_ = floating_->position();
        [[fallthrough]];
    case Drag::MoveFloating:
        floating_->moveTo(floatStart_ + (pixel - dragStart_));
        break;
    case Drag::None:
    case Drag::PendingFill:
    case Drag::Ignore:
        break;
    }
}

void CanvasView::releaseButton(Qt::MouseButton button, QPointF pos, Qt::KeyboardModifiers mods)
{
    if (panning_ && button == panButton_) {
        panning_ = false;
        panButton_ = Qt::NoButton;
        updateCursor();
        update();
        return;
    }
    if (drag_ == Drag::None || button != dragButton_)
        return;
    const QPoint pixel = view_.widgetToPixel(pos);
    switch (drag_) {
    case Drag::Shape:
        shapeConstrain_ = mods & Qt::ShiftModifier;
        shape_->update(dragStart_, pixel, shapeConstrain_);
        break;
    case Drag::Gradient:
        shapeConstrain_ = mods & Qt::ShiftModifier;
        gradient_->update(gradientStart_ + (pixel - dragStart_), shapeConstrain_);
        break;
    case Drag::SelectRect:
        if (pixel != dragStart_)
            selectionMoved_ = true;
        if (selectionMoved_)
            doc_->setSelection(combineSelection(selectionBefore_, rectFromCorners(dragStart_, pixel), selectMode_));
        else if (selectMode_ == SelectionMode::Replace)
            doc_->setSelection(QRegion()); // clique sem arrastar desmarca
        break;
    case Drag::Lasso: {
        if (pixel != lassoPoints_.back())
            lassoPoints_.append(pixel);
        bool moved = false;
        for (const QPoint& p : std::as_const(lassoPoints_))
            moved = moved || p != lassoPoints_.front();
        if (moved)
            doc_->setSelection(combineSelection(selectionBefore_, lassoRegion(lassoPoints_, doc_->sprite().size()),
                                                selectMode_));
        else if (selectMode_ == SelectionMode::Replace)
            doc_->setSelection(QRegion()); // clique sem arrastar desmarca
        lassoPoints_.clear();
        update();
        break;
    }
    case Drag::PendingLift:
        doc_->setSelection(QRect()); // clique sem arrastar dentro da seleção desmarca
        break;
    case Drag::PendingFill:
        commitFloating();
        fillAt(*doc_, layer_, frame_, toolPixel(dragStart_), button == Qt::LeftButton ? primary_ : secondary_,
               options_.fillTolerance, options_.fillContiguous);
        break;
    default:
        break;
    }
    endDrag();
}

void CanvasView::endDrag()
{
    if (stroke_) {
        stroke_->finish();
        stroke_.reset();
    }
    if (tilemap_) {
        const bool tiles = tilemapTool_ == Tool::TileBrush;
        tilemap_->finish(tiles ? (tilemapErase_ ? tr("Apagar peças") : tr("Carimbar peça"))
                               : (tilemapErase_ ? tr("Apagar terreno") : tr("Pintar terreno")));
        tilemap_.reset();
    }
    if (shape_) {
        shape_->commit();
        shape_.reset();
    }
    if (gradient_) {
        gradient_->commit();
        gradient_.reset();
    }
    if (!lassoPoints_.isEmpty()) {
        lassoPoints_.clear();
        update();
    }
    drag_ = Drag::None;
    dragButton_ = Qt::NoButton;
}

void CanvasView::setShapeConstrain(bool on)
{
    if ((drag_ != Drag::Shape && drag_ != Drag::Gradient) || shapeConstrain_ == on)
        return;
    shapeConstrain_ = on;
    if (drag_ == Drag::Shape)
        shape_->update(dragStart_, dragLast_, shapeConstrain_);
    else
        gradient_->update(gradientStart_ + (dragLast_ - dragStart_), shapeConstrain_);
}

void CanvasView::mousePressEvent(QMouseEvent* ev)
{
    updateHover(ev->position());
    pressAt(ev->position(), ev->button(), ev->modifiers(), false);
    ev->accept();
}

void CanvasView::mouseMoveEvent(QMouseEvent* ev)
{
    moveTo(ev->position(), ev->modifiers());
    ev->accept();
}

void CanvasView::mouseReleaseEvent(QMouseEvent* ev)
{
    // O Qt mantém o mouse capturado durante o arrasto, então soltar fora do
    // widget também chega aqui e encerra o traço.
    releaseButton(ev->button(), ev->position(), ev->modifiers());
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
    // A caneta age como o botão esquerdo; a ponta-borracha apaga. Aceitar impede o
    // mouse sintético duplicado.
    switch (ev->type()) {
    case QEvent::TabletPress:
        updateHover(ev->position());
        pressAt(ev->position(), Qt::LeftButton, ev->modifiers(),
                ev->pointerType() == QPointingDevice::PointerType::Eraser);
        break;
    case QEvent::TabletMove:
        moveTo(ev->position(), ev->modifiers());
        break;
    case QEvent::TabletRelease:
        releaseButton(Qt::LeftButton, ev->position(), ev->modifiers());
        break;
    default:
        QWidget::tabletEvent(ev);
        return;
    }
    ev->accept();
}

bool CanvasView::touchEvent(QTouchEvent* ev)
{
    // Só a tela de toque; o touchpad do notebook continua chegando como mouse.
    if (ev->device() && ev->device()->type() != QInputDevice::DeviceType::TouchScreen)
        return false;
    QList<TouchPoint> down, all;
    for (const QEventPoint& p : ev->points()) {
        all.append(TouchPoint{p.id(), p.position()});
        if (p.state() != QEventPoint::State::Released)
            down.append(TouchPoint{p.id(), p.position()});
    }
    const qint64 ms = qint64(ev->timestamp());
    switch (ev->type()) {
    case QEvent::TouchBegin:
        applyGestures(gestures_.begin(down, ms));
        break;
    case QEvent::TouchUpdate:
        applyGestures(down.isEmpty() ? gestures_.end(all, ms) : gestures_.update(down, ms));
        break;
    case QEvent::TouchEnd:
        applyGestures(gestures_.end(all, ms));
        break;
    default:
        applyGestures(gestures_.cancel());
        break;
    }
    ev->accept();
    return true;
}

void CanvasView::applyGestures(const QList<GestureAction>& actions)
{
    for (const GestureAction& a : actions) {
        switch (a.kind) {
        case GestureAction::ToolPress:
            updateHover(a.pos);
            touchPress_ = true;
            pressAt(a.pos, Qt::LeftButton, Qt::NoModifier, false);
            touchPress_ = false;
            break;
        case GestureAction::ToolMove:
            moveTo(a.pos, Qt::NoModifier);
            break;
        case GestureAction::ToolRelease:
            releaseButton(Qt::LeftButton, a.pos, Qt::NoModifier);
            clearHover(); // o dedo não "paira": a marca do pincel não fica na tela
            break;
        case GestureAction::ToolCancel:
            cancelInteraction();
            clearHover();
            break;
        case GestureAction::PanZoomBegin:
            pinchZoomStart_ = view_.zoom();
            pinchAnchor_ = (a.startCenter - view_.offset()) / view_.zoom();
            break;
        case GestureAction::PanZoom: {
            const int zoom = std::clamp(int(std::lround(pinchZoomStart_ * a.scale)), 1, 64);
            const bool changed = zoom != view_.zoom();
            view_.setZoom(zoom);
            view_.setOffset(a.center - pinchAnchor_ * view_.zoom());
            if (changed) {
                emit zoomChanged(view_.zoom());
                emit zoomGesture(view_.zoom());
            }
            update();
            break;
        }
        case GestureAction::PanZoomEnd:
            break;
        case GestureAction::Undo:
            emit undoRequested();
            break;
        case GestureAction::Redo:
            emit redoRequested();
            break;
        }
    }
}

bool CanvasView::event(QEvent* ev)
{
    switch (ev->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
        if (touchEvent(static_cast<QTouchEvent*>(ev)))
            return true;
        break;
    default:
        break;
    }
    // Enter e Esc são do canvas enquanto há conteúdo solto ou um arrasto de forma ou de seleção:
    // o atalho da janela (tocar a animação) não age.
    if (ev->type() == QEvent::ShortcutOverride) {
        const auto* ke = static_cast<QKeyEvent*>(ev);
        const int key = ke->key();
        const bool plain = (ke->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier;
        const bool busy = floating_ || drag_ == Drag::Shape || drag_ == Drag::Gradient || drag_ == Drag::SelectRect;
        if (plain && busy && (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Escape)) {
            ev->accept();
            return true;
        }
    }
    return QWidget::event(ev);
}

void CanvasView::keyPressEvent(QKeyEvent* ev)
{
    switch (ev->key()) {
    case Qt::Key_Space:
        if (!ev->isAutoRepeat() && !spaceHeld_) {
            spaceHeld_ = true;
            updateCursor();
        }
        break;
    case Qt::Key_Shift:
        setShapeConstrain(true);
        break;
    case Qt::Key_Escape:
        if (drag_ == Drag::Shape) {
            shape_->cancel();
            shape_.reset();
            drag_ = Drag::Ignore;
        } else if (drag_ == Drag::Gradient) {
            gradient_->cancel();
            gradient_.reset();
            drag_ = Drag::Ignore;
        } else if (drag_ == Drag::SelectRect) {
            doc_->setSelection(selectionBefore_);
            drag_ = Drag::Ignore;
        } else if (drag_ == Drag::Lasso) {
            lassoPoints_.clear();
            drag_ = Drag::Ignore;
            update();
        } else if (floating_) {
            cancelFloating();
        } else {
            QWidget::keyPressEvent(ev);
            return;
        }
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!floating_) {
            QWidget::keyPressEvent(ev);
            return;
        }
        commitFloating();
        break;
    default:
        QWidget::keyPressEvent(ev);
        return;
    }
    ev->accept();
}

void CanvasView::keyReleaseEvent(QKeyEvent* ev)
{
    switch (ev->key()) {
    case Qt::Key_Space:
        if (!ev->isAutoRepeat()) {
            spaceHeld_ = false;
            updateCursor();
        }
        break;
    case Qt::Key_Shift:
        setShapeConstrain(false);
        break;
    default:
        QWidget::keyReleaseEvent(ev);
        return;
    }
    ev->accept();
}

void CanvasView::leaveEvent(QEvent* ev)
{
    if (drag_ == Drag::None && !panning_)
        clearHover();
    QWidget::leaveEvent(ev);
}

void CanvasView::focusOutEvent(QFocusEvent* ev)
{
    spaceHeld_ = false;
    updateCursor();
    QWidget::focusOutEvent(ev);
}
