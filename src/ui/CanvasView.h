#pragma once

#include "Effects.h"
#include "Onion.h"
#include "ToolOptions.h"
#include "TouchGestures.h"
#include "ViewTransform.h"

#include <QHash>
#include <QImage>
#include <QList>
#include <QPoint>
#include <QRgb>
#include <QWidget>

#include "SelectionShapes.h"

#include <memory>

class Document;
struct PaletteVariant;
class QTouchEvent;
class FloatingSelection;
class GradientSession;
class ShapeSession;
class StrokeSession;
class TilemapStroke;

// A ordem escolhe o ícone em toolIconKeys(): novas ferramentas entram no fim.
// TileBrush e TerrainBrush só funcionam numa camada de tilemap (ver TilemapOps).
enum class Tool {
    Pencil,
    Eraser,
    Bucket,
    Line,
    Rectangle,
    Ellipse,
    Select,
    Move,
    Eyedropper,
    MagicWand,
    Lasso,
    Gradient,
    TileBrush,
    TerrainBrush
};

// Área de desenho: mostra o quadro atual ampliado sem suavização, com o onion skin por baixo,
// e recebe as ferramentas (mouse, mesa digitalizadora ou toque), zoom pela roda e arrasto da vista.
// Toque: um dedo usa a ferramenta, dois movem e ampliam (pinça), toque rápido com dois dedos pede
// Desfazer e com três Refazer (ver TouchGestures).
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

    // Encerra a interação em andamento; fora de Select/Move, confirma o conteúdo solto.
    void setTool(Tool t);
    Tool tool() const { return tool_; }
    void setToolOptions(const ToolOptions& o);
    const ToolOptions& toolOptions() const { return options_; }
    void setColors(QRgb primary, QRgb secondary);
    // Peça do Pincel de peça e terreno do Pincel de terreno (−1 = nenhum: o botão esquerdo não faz nada).
    void setCurrentTile(int tile) { currentTile_ = tile; }
    int currentTile() const { return currentTile_; }
    void setCurrentTerrain(int terrain) { currentTerrain_ = terrain; }
    int currentTerrain() const { return currentTerrain_; }
    // Trocar de camada ou de quadro confirma o conteúdo solto.
    void setCurrentLayer(int l);
    void setCurrentFrame(int f);
    int currentLayer() const { return layer_; }
    int currentFrame() const { return frame_; }
    void setGridVisible(bool on);
    bool gridVisible() const { return gridVisible_; }
    // Grade personalizada: 0 = desligada; senão, o tamanho da célula em pixels do sprite.
    void setCustomGrid(int cell);
    int customGrid() const { return customGrid_; }
    // Modo ladrilho: o quadro repetido 3×3 em volta do sprite; traços e formas atravessam as bordas,
    // e balde e conta-gotas num vizinho agem no pixel correspondente.
    void setTiled(bool on);
    bool isTiled() const { return tiled_; }
    // Ver › Slices: contorno, centro 9-slice e pivô de cada slice do sprite (ligado por padrão).
    void setSlicesVisible(bool on);
    bool slicesVisible() const { return slicesVisible_; }
    // Variação de paleta só na tela (−1 = original; índice que não existe mostra o original). Pintura,
    // conta-gotas e arquivo continuam com as cores reais.
    void setPaletteVariant(int index);
    int paletteVariant() const { return paletteVariant_; }

    bool hasFloating() const { return floating_ != nullptr; }
    // Pontos do laço sendo arrastado (vazio fora do arrasto).
    QVector<QPoint> lassoPreview() const { return lassoPoints_; }
    void commitFloating();
    void cancelFloating();
    // Confirma traço, forma ou conteúdo solto em andamento.
    void finishInteraction();
    // Desiste do que o botão (ou dedo) está fazendo: traço e forma somem, o retângulo de seleção
    // volta à seleção de antes, o conteúdo solto volta para onde estava no começo do arrasto.
    // Nada vai para o desfazer.
    void cancelInteraction();
    // "Desenhar só com a caneta": um dedo só move a vista; caneta e mouse continuam desenhando.
    void setPenOnly(bool on);
    bool penOnly() const { return gestures_.penOnly(); }
    // Conteúdo solto no canto da seleção, ou em (0,0) sem seleção; troca para a ferramenta Mover.
    void pasteImage(const QImage& image);

    ViewTransform& view() { return view_; }

    // Fundo e efeitos do tema em volta do desenho (sem tema: fundo liso).
    void setTheme(const Theme& theme);
    void setEffectsLevel(EffectsLevel level);

public slots:
    // Instante dos efeitos (s): repinta só a região fora do sprite, e nada se o fundo não anima.
    void advanceEffects(double seconds);

    void zoomToFit();
    void zoomTo100();
    void zoomIn();
    void zoomOut();

signals:
    void hoverPixelChanged(QPoint pixel, bool insideSprite);
    void zoomChanged(int zoom);
    void colorPicked(QRgb color, bool primary);
    void toolChanged(Tool tool);
    void floatingChanged(bool floating);
    // O botão desceu com uma ferramenta (não no arrasto da vista).
    void interactionStarted();
    // Toque rápido com dois dedos (Desfazer) e com três (Refazer).
    void undoRequested();
    void redoRequested();
    // O zoom mudou pela pinça (também sai em zoomChanged).
    void zoomGesture(int zoom);
    // Pincel de peça ou de terreno usado fora de uma camada de tilemap editável.
    void tilemapToolRefused();

protected:
    bool event(QEvent* ev) override;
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
    // O que o botão pressionado está fazendo.
    // PendingFill: balde pelo toque, que só preenche quando o dedo sai (o primeiro dedo de uma pinça
    // não pode deixar um preenchimento).
    enum class Drag {
        None,
        Stroke,
        Shape,
        Gradient,
        Pick,
        SelectRect,
        Lasso,
        PendingLift,
        PendingFill,
        MoveFloating,
        Tilemap,
        Ignore
    };

    bool touchEvent(QTouchEvent* ev);
    void applyGestures(const QList<GestureAction>& actions);
    void pressAt(QPointF pos, Qt::MouseButton button, Qt::KeyboardModifiers mods, bool eraserTip);
    void moveTo(QPointF pos, Qt::KeyboardModifiers mods);
    void releaseButton(Qt::MouseButton button, QPointF pos, Qt::KeyboardModifiers mods);
    void endDrag();
    // Pincel de peça/terreno nas células da linha entre a última célula e a do pixel (ignora fora da grade).
    void tilemapTo(QPoint pixel);
    void applyTilemapCell(QPoint cell);
    void pick(QPoint pixel, bool primary);
    bool liftFloating();
    void setShapeConstrain(bool on);
    void updateHover(QPointF pos);
    void clearHover();
    void onPixelsChanged(int layer, int frame, const QRect& rect);
    void onLayersChanged();
    void onFramesChanged();
    void onSizeChanged();
    void clampIndices();
    void invalidateOnion();
    void applyZoom(int newZoom, QPointF anchor);
    void fitIfPending();
    void updateCursor();
    QSize spriteSize() const;
    QRect hoverWidgetRect() const;
    QRectF drawingRect() const;         // na tela: o sprite, ou os 3×3 no modo ladrilho
    QPoint toolPixel(QPoint p) const;   // dobrado para dentro do sprite no modo ladrilho
    void updatePixels(const QRect& r);  // repinta a área (e as cópias dos vizinhos no modo ladrilho)
    bool showsBrushFootprint() const;
    const QImage& composite(); // o mostrado: com a variação de paleta, se houver
    const PaletteVariant* activeVariant() const;
    // Silhuetas do onion skin do quadro atual (refeitas só quando algo muda).
    const QList<QImage>& onionImages();
    // Camadas de referência visíveis por trás (behind) ou por cima do desenho, suaves no zoom atual.
    // As versões reduzidas usadas entram em `used` (vira o cache no fim da pintura).
    void drawReferences(QPainter& p, const QRectF& spriteRect, bool behind, QHash<qint64, QImage>& used);
    void drawSlices(QPainter& p);

    Document* doc_ = nullptr;
    // Referências reduzidas para o tamanho na tela (chave: cacheKey da imagem original).
    QHash<qint64, QImage> referenceCache_;
    ViewTransform view_;
    Backdrop backdrop_;
    double effectsTime_ = 0;
    Tool tool_ = Tool::Pencil;
    ToolOptions options_;
    QRgb primary_ = qRgba(0, 0, 0, 255);
    QRgb secondary_ = qRgba(255, 255, 255, 255);
    int layer_ = 0;
    int frame_ = 0;
    bool gridVisible_ = true;
    bool tiled_ = false;
    bool slicesVisible_ = true;
    int customGrid_ = 0;
    bool fitPending_ = false;
    // Vista do último "ajustar" (ao abrir ou pelo menu). Enquanto a vista for essa, mudar o tamanho
    // do canvas ajusta de novo: a janela pode aparecer num tamanho e o sistema esticá-la depois.
    bool fitted_ = false;
    int fitZoom_ = 0;
    QPointF fitOffset_;

    QImage composite_;
    QImage variantComposite_; // composite_ com a variação; nulo = refazer
    int paletteVariant_ = -1;
    bool compositeDirty_ = true;
    QList<OnionFrame> onionFrames_;
    QList<QImage> onionImages_;
    bool onionDirty_ = true;

    Drag drag_ = Drag::None;
    Qt::MouseButton dragButton_ = Qt::NoButton;
    QPoint dragStart_;   // pixel onde o botão desceu
    QPoint dragLast_;    // último pixel do arrasto
    QPoint floatStart_;  // posição do conteúdo solto no início do arrasto
    QRegion selectionBefore_;
    bool selectionMoved_ = false;
    SelectionMode selectMode_ = SelectionMode::Replace; // Shift soma, Alt tira (na hora do clique)
    QVector<QPoint> lassoPoints_;
    // Contorno tracejado da seleção, refeito só quando a seleção muda.
    QRegion outlineFor_;
    RegionOutline outline_;
    bool shapeConstrain_ = false;
    std::unique_ptr<StrokeSession> stroke_;
    std::unique_ptr<ShapeSession> shape_;
    std::unique_ptr<GradientSession> gradient_;
    std::unique_ptr<TilemapStroke> tilemap_;
    Tool tilemapTool_ = Tool::TileBrush;
    bool tilemapErase_ = false;
    QPoint tilemapCell_;
    int currentTile_ = -1;
    int currentTerrain_ = -1;
    QPoint gradientStart_; // início do degradê, já dobrado para dentro do sprite no modo ladrilho
    std::unique_ptr<FloatingSelection> floating_;

    int wheelAccum_ = 0; // deltas da roda ainda abaixo de um passo (120)

    TouchGestures gestures_;
    bool touchPress_ = false; // pressAt chamado por um dedo (ToolPress)
    int pinchZoomStart_ = 1;
    QPointF pinchAnchor_; // ponto do sprite (em pixels, fracionário) sob o centro dos dedos

    bool spaceHeld_ = false;
    bool panning_ = false;
    Qt::MouseButton panButton_ = Qt::NoButton;
    QPointF panStart_;
    QPointF panOffsetStart_;

    bool hoverInside_ = false;
    bool hasHover_ = false;
    QPoint hoverPixel_;
};
