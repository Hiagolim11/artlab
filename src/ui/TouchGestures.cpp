#include "TouchGestures.h"

#include <QLineF>

#include <algorithm>

namespace {

QPointF centerOf(const QList<TouchPoint>& points)
{
    QPointF sum;
    for (const TouchPoint& p : points)
        sum += p.pos;
    return points.isEmpty() ? QPointF() : sum / double(points.size());
}

double spreadOf(const QList<TouchPoint>& points, QPointF center)
{
    if (points.size() < 2)
        return 0;
    double sum = 0;
    for (const TouchPoint& p : points)
        sum += QLineF(center, p.pos).length();
    return sum / double(points.size());
}

GestureAction action(GestureAction::Kind kind)
{
    GestureAction a;
    a.kind = kind;
    return a;
}

GestureAction toolAction(GestureAction::Kind kind, QPointF pos)
{
    GestureAction a = action(kind);
    a.pos = pos;
    return a;
}

} // namespace

void TouchGestures::reset()
{
    mode_ = Mode::Idle;
    maxFingers_ = 0;
    moved_ = false;
    starts_.clear();
    panFingers_ = 0;
}

void TouchGestures::track(const QList<TouchPoint>& points)
{
    for (const TouchPoint& p : points) {
        const auto it = starts_.constFind(p.id);
        if (it == starts_.constEnd())
            starts_.insert(p.id, p.pos);
        else if (QLineF(*it, p.pos).length() > kTapSlop)
            moved_ = true;
    }
    maxFingers_ = std::max(maxFingers_, int(points.size()));
}

GestureAction TouchGestures::panBegin(const QList<TouchPoint>& points)
{
    panFingers_ = int(points.size());
    panStartCenter_ = centerOf(points);
    panStartSpread_ = spreadOf(points, panStartCenter_);
    GestureAction a = action(GestureAction::PanZoomBegin);
    a.startCenter = panStartCenter_;
    a.center = panStartCenter_;
    return a;
}

GestureAction TouchGestures::panNow(const QList<TouchPoint>& points) const
{
    GestureAction a = action(GestureAction::PanZoom);
    a.startCenter = panStartCenter_;
    a.center = centerOf(points);
    const double spread = spreadOf(points, a.center);
    a.scale = panStartSpread_ > 0 && spread > 0 ? spread / panStartSpread_ : 1.0;
    return a;
}

QList<GestureAction> TouchGestures::begin(const QList<TouchPoint>& points, qint64 ms)
{
    reset();
    startMs_ = ms;
    return update(points, ms);
}

QList<GestureAction> TouchGestures::update(const QList<TouchPoint>& points, qint64 /*ms*/)
{
    track(points);
    const int n = int(points.size());
    QList<GestureAction> out;
    if (n == 0)
        return out;
    const bool panAllowed = n >= 2 || penOnly_;
    switch (mode_) {
    case Mode::Idle:
        if (panAllowed) {
            mode_ = Mode::PanZoom;
            out << panBegin(points);
        } else {
            mode_ = Mode::Tool;
            toolPos_ = points.first().pos;
            out << toolAction(GestureAction::ToolPress, toolPos_);
        }
        break;
    case Mode::Tool:
        if (n >= 2) {
            out << toolAction(GestureAction::ToolCancel, toolPos_);
            mode_ = Mode::PanZoom;
            out << panBegin(points);
        } else if (points.first().pos != toolPos_) {
            toolPos_ = points.first().pos;
            out << toolAction(GestureAction::ToolMove, toolPos_);
        }
        break;
    case Mode::PanZoom:
        if (!panAllowed) {
            mode_ = Mode::Blocked; // o dedo que sobrou não desenha nem move
        } else if (n != panFingers_) {
            out << panBegin(points); // outra base: a vista não pula quando entra ou sai um dedo
        } else {
            out << panNow(points);
        }
        break;
    case Mode::Blocked:
        if (panAllowed) {
            mode_ = Mode::PanZoom;
            out << panBegin(points);
        }
        break;
    }
    return out;
}

QList<GestureAction> TouchGestures::end(const QList<TouchPoint>& points, qint64 ms)
{
    track(points);
    QList<GestureAction> out;
    switch (mode_) {
    case Mode::Idle:
        break;
    case Mode::Tool:
        if (!points.isEmpty())
            toolPos_ = points.first().pos;
        out << toolAction(GestureAction::ToolRelease, toolPos_);
        break;
    case Mode::PanZoom:
    case Mode::Blocked: {
        const bool tap = ms - startMs_ < kTapMs && !moved_;
        if (tap && maxFingers_ == 2) {
            out << action(GestureAction::Undo);
        } else if (tap && maxFingers_ == 3) {
            out << action(GestureAction::Redo);
        } else {
            GestureAction a = action(GestureAction::PanZoomEnd);
            a.startCenter = panStartCenter_;
            a.center = centerOf(points);
            out << a;
        }
        break;
    }
    }
    reset();
    return out;
}

QList<GestureAction> TouchGestures::cancel()
{
    QList<GestureAction> out;
    if (mode_ == Mode::Tool)
        out << toolAction(GestureAction::ToolCancel, toolPos_);
    else if (mode_ == Mode::PanZoom || mode_ == Mode::Blocked)
        out << action(GestureAction::PanZoomEnd);
    reset();
    return out;
}
