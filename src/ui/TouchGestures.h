#pragma once

#include <QHash>
#include <QList>
#include <QPointF>

// Dedos na tela → o que o canvas faz. Puro (sem widgets), para testar sem tela de toque.
//
// Um dedo usa a ferramenta (ToolPress/Move/Release). Dois ou mais movem e ampliam a vista
// (PanZoomBegin/PanZoom/PanZoomEnd); se um dedo já estava desenhando, o segundo cancela a ação
// (ToolCancel, sem entrada no desfazer). Toque rápido (< 250 ms, nenhum dedo andou mais de 10 px)
// com dois dedos é Desfazer, com três é Refazer, no lugar do PanZoomEnd. Depois de um gesto de
// dois ou mais dedos, o dedo que sobra não desenha até todos saírem. No modo "só caneta" um dedo
// também só move a vista.

struct TouchPoint
{
    int id;
    QPointF pos;
};

struct GestureAction
{
    enum Kind { ToolPress, ToolMove, ToolRelease, ToolCancel, PanZoomBegin, PanZoom, PanZoomEnd, Undo, Redo };
    Kind kind = ToolPress;
    QPointF pos;         // Tool*: posição do dedo
    QPointF startCenter; // PanZoom*: centro dos dedos no começo (ou no último PanZoomBegin)
    QPointF center;      // PanZoom*: centro agora
    double scale = 1.0;  // PanZoom: distância média ao centro agora / no começo (1 com um dedo)
};

class TouchGestures
{
public:
    static constexpr qint64 kTapMs = 250;
    static constexpr double kTapSlop = 10.0;

    void setPenOnly(bool on) { penOnly_ = on; }
    bool penOnly() const { return penOnly_; }

    // points: os dedos na tela agora; ms: horário do evento.
    QList<GestureAction> begin(const QList<TouchPoint>& points, qint64 ms);
    QList<GestureAction> update(const QList<TouchPoint>& points, qint64 ms);
    // Todos os dedos saíram; points: onde estavam ao sair.
    QList<GestureAction> end(const QList<TouchPoint>& points, qint64 ms);
    // O sistema cancelou o toque.
    QList<GestureAction> cancel();

private:
    enum class Mode { Idle, Tool, PanZoom, Blocked };

    void track(const QList<TouchPoint>& points);
    GestureAction panBegin(const QList<TouchPoint>& points);
    GestureAction panNow(const QList<TouchPoint>& points) const;
    void reset();

    bool penOnly_ = false;
    Mode mode_ = Mode::Idle;
    qint64 startMs_ = 0;
    int maxFingers_ = 0;
    bool moved_ = false;
    QHash<int, QPointF> starts_; // onde cada dedo encostou
    QPointF toolPos_;
    int panFingers_ = 0;
    QPointF panStartCenter_;
    double panStartSpread_ = 0;
};
