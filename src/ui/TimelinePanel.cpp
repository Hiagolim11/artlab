#include "TimelinePanel.h"

#include "Document.h"
#include "FrameOps.h"
#include "Sprite.h"
#include "Tags.h"
#include "TouchLayout.h"
#include "UiMode.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kNames = 72;


} // namespace

class TimelineGrid : public QWidget
{
public:
    explicit TimelineGrid(TimelinePanel* panel)
        : QWidget(nullptr)
        , panel_(panel)
    {
        setObjectName(QStringLiteral("timelineGrid"));
        setFocusPolicy(Qt::ClickFocus);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        panel_->paintGrid(p);
    }
    void mousePressEvent(QMouseEvent* ev) override
    {
        if (ev->button() == Qt::LeftButton)
            panel_->gridPressed(ev->position().toPoint(), ev->modifiers());
    }
    void mouseMoveEvent(QMouseEvent* ev) override
    {
        if (ev->buttons() & Qt::LeftButton)
            panel_->gridMoved(ev->position().toPoint());
    }
    void mouseReleaseEvent(QMouseEvent* ev) override
    {
        if (ev->button() == Qt::LeftButton)
            panel_->gridReleased(ev->position().toPoint());
    }

private:
    TimelinePanel* panel_;
};

TimelinePanel::TimelinePanel(QWidget* parent)
    : QWidget(parent)
{
    if (touchUi()) { // células e cabeçalho do tamanho de um dedo
        header_ = kTouchTarget;
        cell_ = kTouchTarget;
        tagBar_ = kTouchTarget / 2;
    }
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    auto makeButton = [this](const char* name, const QString& text, const QString& tip) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(QLatin1String(name));
        b->setToolTip(tip);
        return b;
    };

    auto* frameRow = new QHBoxLayout;
    addButton_ = makeButton("addFrameButton", tr("Novo quadro"), tr("Quadro vazio depois do atual"));
    duplicateButton_ = makeButton("duplicateFrameButton", tr("Duplicar"), tr("Cópia do quadro atual depois dele"));
    deleteButton_ = makeButton("deleteFrameButton", tr("Apagar"), tr("Apagar o quadro atual"));
    leftButton_ = makeButton("moveFrameLeftButton", QStringLiteral("◀"), tr("Mover o quadro para a esquerda"));
    rightButton_ = makeButton("moveFrameRightButton", QStringLiteral("▶"), tr("Mover o quadro para a direita"));
    playButton_ = makeButton("playButton", tr("Tocar"), tr("Tocar ou pausar a animação (Enter)"));
    playButton_->setCheckable(true);
    durationSpin_ = new QSpinBox(this);
    durationSpin_->setObjectName(QStringLiteral("durationSpin"));
    durationSpin_->setRange(kMinFrameMs, kMaxFrameMs);
    durationSpin_->setSuffix(tr(" ms"));
    durationSpin_->setKeyboardTracking(false);
    durationSpin_->setToolTip(tr("Duração dos quadros selecionados"));
    fpsLabel_ = new QLabel(this);
    fpsLabel_->setObjectName(QStringLiteral("fpsLabel"));
    for (QWidget* w : {static_cast<QWidget*>(addButton_), static_cast<QWidget*>(duplicateButton_),
                       static_cast<QWidget*>(deleteButton_), static_cast<QWidget*>(leftButton_),
                       static_cast<QWidget*>(rightButton_), static_cast<QWidget*>(playButton_)})
        frameRow->addWidget(w);
    frameRow->addSpacing(8);
    frameRow->addWidget(new QLabel(tr("Duração"), this));
    frameRow->addWidget(durationSpin_);
    frameRow->addWidget(fpsLabel_);
    frameRow->addStretch(1);
    layout->addLayout(frameRow);

    auto* onionRow = new QHBoxLayout;
    onionCheck_ = new QCheckBox(tr("Onion skin"), this);
    onionCheck_->setObjectName(QStringLiteral("onionCheck"));
    auto makeSpin = [this](const char* name, int max, const QString& suffix) {
        auto* s = new QSpinBox(this);
        s->setObjectName(QLatin1String(name));
        s->setRange(0, max);
        s->setSuffix(suffix);
        return s;
    };
    onionBeforeSpin_ = makeSpin("onionBeforeSpin", 10, QString());
    onionAfterSpin_ = makeSpin("onionAfterSpin", 10, QString());
    onionOpacitySpin_ = makeSpin("onionOpacitySpin", 100, tr("%"));
    onionRow->addWidget(onionCheck_);
    onionRow->addWidget(new QLabel(tr("Antes"), this));
    onionRow->addWidget(onionBeforeSpin_);
    onionRow->addWidget(new QLabel(tr("Depois"), this));
    onionRow->addWidget(onionAfterSpin_);
    onionRow->addWidget(new QLabel(tr("Opacidade"), this));
    onionRow->addWidget(onionOpacitySpin_);
    onionRow->addStretch(1);
    layout->addLayout(onionRow);

    grid_ = new TimelineGrid(this);
    auto* scroll = new QScrollArea(this);
    scroll->setWidget(grid_);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    layout->addWidget(scroll, 1);

    auto add = [this](bool duplicate) {
        const int f = doc_ ? addFrame(*doc_, frame_, duplicate) : -1;
        if (f >= 0) // −1: limite de quadros, nada mudou
            select(f, {});
    };
    connect(addButton_, &QPushButton::clicked, this, [add] { add(false); });
    connect(duplicateButton_, &QPushButton::clicked, this, [add] { add(true); });
    connect(deleteButton_, &QPushButton::clicked, this, [this] {
        if (doc_ && deleteFrame(*doc_, frame_))
            select(std::min(frame_, frameCount() - 1), {});
    });
    connect(leftButton_, &QPushButton::clicked, this, [this] { moveCurrentBy(-1); });
    connect(rightButton_, &QPushButton::clicked, this, [this] { moveCurrentBy(1); });
    connect(playButton_, &QPushButton::toggled, this, [this](bool on) {
        playButton_->setText(on ? tr("Pausar") : tr("Tocar"));
    });
    connect(playButton_, &QPushButton::clicked, this, [this](bool on) { emit playToggled(on); });
    connect(durationSpin_, &QSpinBox::valueChanged, this, [this](int ms) {
        if (doc_ && !syncing_)
            setFrameDuration(*doc_, selected_, ms);
    });
    connect(onionCheck_, &QCheckBox::toggled, this, &TimelinePanel::applyOnion);
    for (QSpinBox* s : {onionBeforeSpin_, onionAfterSpin_, onionOpacitySpin_})
        connect(s, &QSpinBox::valueChanged, this, &TimelinePanel::applyOnion);

    if (touchUi())
        enlargeForTouch(this);
    updateControls();
}

void TimelinePanel::setDocument(Document* doc)
{
    if (doc_)
        disconnect(doc_, nullptr, this, nullptr);
    doc_ = doc;
    frame_ = 0;
    layer_ = 0;
    anchor_ = 0;
    selected_ = {0};
    dragFrom_ = dragTo_ = -1;
    if (doc_) {
        connect(doc_, &Document::framesChanged, this, &TimelinePanel::onFramesChanged);
        connect(doc_, &Document::layersChanged, this, &TimelinePanel::onLayersChanged);
        connect(doc_, &Document::onionChanged, this, &TimelinePanel::updateControls);
        connect(doc_, &Document::pixelsChanged, grid_, qOverload<>(&QWidget::update));
    }
    updateControls();
}

int TimelinePanel::frameCount() const
{
    return doc_ ? doc_->sprite().frameCount() : 0;
}

int TimelinePanel::layerCount() const
{
    return doc_ ? doc_->sprite().layerCount() : 0;
}

QRect TimelinePanel::headerRect(int frame) const
{
    if (frame < 0 || frame >= frameCount())
        return {};
    return QRect(kNames + frame * cell_, tagBar_, cell_, header_);
}

QRect TimelinePanel::tagRect(int index) const
{
    if (!doc_ || index < 0 || index >= int(doc_->sprite().tags().size()))
        return {};
    const FrameTag& t = doc_->sprite().tags()[size_t(index)];
    const QRect first = headerRect(t.from);
    const QRect last = headerRect(t.to);
    if (!first.isValid() || !last.isValid())
        return {};
    return QRect(QPoint(first.left(), 1), QPoint(last.right() - 1, tagBar_ - 3));
}

QRect TimelinePanel::cellRect(int layer, int frame) const
{
    if (frame < 0 || frame >= frameCount() || layer < 0 || layer >= layerCount())
        return {};
    const int row = layerCount() - 1 - layer;
    return QRect(kNames + frame * cell_, tagBar_ + header_ + row * cell_, cell_, cell_);
}

int TimelinePanel::frameAtX(int x) const
{
    if (x < kNames)
        return -1;
    const int f = (x - kNames) / cell_;
    return f < frameCount() ? f : -1;
}

int TimelinePanel::layerAtY(int y) const
{
    if (y < tagBar_ + header_)
        return -1;
    const int row = (y - tagBar_ - header_) / cell_;
    return row < layerCount() ? layerCount() - 1 - row : -1;
}

QSize TimelinePanel::gridSize() const
{
    return QSize(kNames + frameCount() * cell_ + 1, tagBar_ + header_ + layerCount() * cell_ + 1);
}

void TimelinePanel::setCurrentFrame(int f)
{
    select(f, {});
}

void TimelinePanel::setCurrentLayer(int l)
{
    if (!doc_)
        return;
    l = std::clamp(l, 0, layerCount() - 1);
    const bool changed = l != layer_;
    layer_ = l;
    grid_->update();
    if (changed)
        emit currentLayerChanged(layer_);
}

void TimelinePanel::select(int frame, QList<int> selection)
{
    const int count = std::max(frameCount(), 1);
    frame = std::clamp(frame, 0, count - 1);
    selection.removeIf([count](int f) { return f < 0 || f >= count; });
    if (!selection.contains(frame))
        selection.append(frame);
    std::sort(selection.begin(), selection.end());
    selection.erase(std::unique(selection.begin(), selection.end()), selection.end());
    if (selection.size() == 1)
        anchor_ = frame;
    const bool changed = frame != frame_;
    frame_ = frame;
    selected_ = selection;
    updateControls();
    if (changed)
        emit currentFrameChanged(frame_);
}

void TimelinePanel::moveCurrentBy(int delta)
{
    if (!doc_)
        return;
    const int to = frame_ + delta;
    if (moveFrame(*doc_, frame_, to))
        select(to, {});
}

void TimelinePanel::gridPressed(QPoint pos, Qt::KeyboardModifiers mods)
{
    if (!doc_)
        return;
    if (pos.y() < tagBar_) { // faixa de tags: só a tag clicada, sem mexer no quadro
        for (int i = 0; i < int(doc_->sprite().tags().size()); ++i)
            if (tagRect(i).adjusted(0, -1, 0, 2).contains(pos))
                emit tagClicked(i);
        return;
    }
    const int f = frameAtX(pos.x());
    if (f < 0)
        return;
    const bool header = pos.y() < tagBar_ + header_;
    if (!header) {
        const int l = layerAtY(pos.y());
        if (l < 0)
            return;
        setCurrentLayer(l);
    }
    if (mods & Qt::ShiftModifier) {
        QList<int> range;
        for (int i = std::min(anchor_, f); i <= std::max(anchor_, f); ++i)
            range.append(i);
        const int anchor = anchor_;
        select(f, range);
        anchor_ = anchor;
    } else if (mods & Qt::ControlModifier) {
        QList<int> selection = selected_;
        if (selection.contains(f)) {
            if (selection.size() == 1)
                return;
            selection.removeAll(f);
            select(f == frame_ ? selection.last() : frame_, selection);
        } else {
            selection.append(f);
            select(f, selection);
        }
        anchor_ = f;
    } else {
        select(f, {});
        if (header) {
            dragFrom_ = f;
            dragTo_ = f;
        }
    }
}

void TimelinePanel::gridMoved(QPoint pos)
{
    if (dragFrom_ < 0)
        return;
    const int f = pos.x() < kNames ? 0 : std::min((pos.x() - kNames) / cell_, frameCount() - 1);
    if (f != dragTo_) {
        dragTo_ = f;
        grid_->update();
    }
}

void TimelinePanel::gridReleased(QPoint pos)
{
    if (dragFrom_ < 0)
        return;
    gridMoved(pos);
    const int from = dragFrom_;
    const int to = dragTo_;
    dragFrom_ = dragTo_ = -1;
    grid_->update();
    if (doc_ && to != from && moveFrame(*doc_, from, to))
        select(to, {});
}

void TimelinePanel::onFramesChanged()
{
    dragFrom_ = dragTo_ = -1;
    select(frame_, selected_);
}

void TimelinePanel::onLayersChanged()
{
    // Numa troca de estrutura, layersChanged chega antes de framesChanged: limita os dois aqui.
    setCurrentLayer(layer_);
    select(frame_, selected_);
}

void TimelinePanel::applyOnion()
{
    if (!doc_ || syncing_)
        return;
    OnionSettings o = doc_->sprite().onion();
    o.enabled = onionCheck_->isChecked();
    o.before = onionBeforeSpin_->value();
    o.after = onionAfterSpin_->value();
    o.opacityPercent = onionOpacitySpin_->value();
    doc_->setOnion(o);
}

void TimelinePanel::setPlaying(bool playing)
{
    const QSignalBlocker block(playButton_);
    playButton_->setChecked(playing);
    playButton_->setText(playing ? tr("Pausar") : tr("Tocar"));
}

void TimelinePanel::updateControls()
{
    const bool has = doc_ != nullptr;
    const int count = frameCount();
    addButton_->setEnabled(has);
    duplicateButton_->setEnabled(has);
    deleteButton_->setEnabled(has && count > 1);
    leftButton_->setEnabled(has && frame_ > 0);
    rightButton_->setEnabled(has && frame_ < count - 1);
    playButton_->setEnabled(has);
    for (QWidget* w : {static_cast<QWidget*>(durationSpin_), static_cast<QWidget*>(onionCheck_),
                       static_cast<QWidget*>(onionBeforeSpin_), static_cast<QWidget*>(onionAfterSpin_),
                       static_cast<QWidget*>(onionOpacitySpin_)})
        w->setEnabled(has);

    const bool was = syncing_;
    syncing_ = true;
    if (has) {
        const int ms = doc_->sprite().frame(frame_).durationMs;
        durationSpin_->setValue(ms);
        fpsLabel_->setText(tr("%1 fps").arg(QLocale().toString(1000.0 / ms, 'f', 1)));
        const OnionSettings& o = doc_->sprite().onion();
        onionCheck_->setChecked(o.enabled);
        onionBeforeSpin_->setValue(o.before);
        onionAfterSpin_->setValue(o.after);
        onionOpacitySpin_->setValue(o.opacityPercent);
    } else {
        fpsLabel_->clear();
    }
    syncing_ = was;

    grid_->setMinimumSize(gridSize());
    grid_->update();
}

void TimelinePanel::paintGrid(QPainter& p)
{
    // Cores da paleta do app (o tema define): fundo = Base, células = Window, linhas = Mid,
    // cabeçalho = AlternateBase, destaque = Highlight (o quadro atual pulsa).
    const QPalette& pal = palette();
    const QColor gridBackground = pal.color(QPalette::Base);
    const QColor cellFill = pal.color(QPalette::Window);
    const QColor cellLine = pal.color(QPalette::Mid);
    const QColor headerFill = pal.color(QPalette::AlternateBase);
    const QColor text = pal.color(QPalette::Text);
    const QColor accent = pal.color(QPalette::Highlight);
    auto blend = [](const QColor& a, const QColor& b, qreal t) {
        return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                                a.blueF() + (b.blueF() - a.blueF()) * t);
    };
    const QColor headerSelected = blend(headerFill, accent, 0.35);
    const QColor currentLayer = blend(cellFill, accent, 0.22);
    const QColor currentHeader = blend(headerFill, accent, pulse_);
    p.fillRect(grid_->rect(), gridBackground);
    if (!doc_)
        return;
    const Sprite& s = doc_->sprite();
    QFont small = p.font();
    small.setPixelSize(10);
    p.setFont(small);

    for (int f = 0; f < s.frameCount(); ++f) {
        const QRect h = headerRect(f);
        p.fillRect(h, f == frame_ ? currentHeader : (selected_.contains(f) ? headerSelected : headerFill));
        p.setPen(f == frame_ && pulse_ > 0.5 ? pal.color(QPalette::HighlightedText) : text);
        p.drawText(h, Qt::AlignCenter, QString::number(f + 1));
    }

    for (int i = 0; i < int(s.tags().size()); ++i) {
        const FrameTag& t = s.tags()[size_t(i)];
        const QRect r = tagRect(i);
        const QColor color = QColor::fromRgb(t.color);
        p.fillRect(r, color);
        p.setPen(color.lightnessF() > 0.6 ? Qt::black : Qt::white);
        p.drawText(r.adjusted(3, 0, -2, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   p.fontMetrics().elidedText(t.name, Qt::ElideRight, r.width() - 5));
    }

    for (int l = 0; l < s.layerCount(); ++l) {
        const QRect row = cellRect(l, 0);
        const QRect name(0, row.top(), kNames, cell_);
        p.fillRect(name, l == layer_ ? currentLayer : gridBackground);
        p.setPen(s.layerShown(l) ? text : text.darker(170));
        // Linha de grupo em negrito; camadas do grupo recuadas.
        const bool groupRow = s.isGroup(l);
        const int indent = s.groupOf(l) >= 0 ? 12 : 4;
        QFont rowFont = small;
        rowFont.setBold(groupRow);
        p.setFont(rowFont);
        p.drawText(name.adjusted(indent, 0, -2, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   p.fontMetrics().elidedText(s.layer(l).name, Qt::ElideRight, kNames - indent - 2));
        p.setFont(small);
        for (int f = 0; f < s.frameCount(); ++f) {
            const QRect c = cellRect(l, f);
            p.fillRect(c, selected_.contains(f) ? currentLayer : cellFill);
            p.setPen(cellLine);
            p.drawRect(c.adjusted(0, 0, -1, -1));
            if (groupRow)
                continue; // o grupo não tem cels
            const QRectF dot = QRectF(c).adjusted(6.5, 6.5, -6.5, -6.5);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(text, 1.2));
            p.setBrush(s.cel(l, f).isNull() ? Qt::NoBrush : QBrush(text));
            p.drawEllipse(dot);
            p.setBrush(Qt::NoBrush);
            p.setRenderHint(QPainter::Antialiasing, false);
        }
        // Cels ligadas vizinhas: um traço unindo os pontos (sameCel só compara ponteiros).
        for (int f = 0; f + 1 < s.frameCount(); ++f) {
            if (!s.sameCel(l, f, f + 1))
                continue;
            const QRect a = cellRect(l, f);
            const QRect b = cellRect(l, f + 1);
            const int y = a.center().y();
            p.fillRect(QRect(QPoint(a.right() - 6, y - 1), QPoint(b.left() + 6, y)), text);
        }
    }

    const QRect current = cellRect(layer_, frame_);
    if (current.isValid()) {
        QColor outline = accent;
        outline.setAlphaF(0.45 + 0.55 * pulse_);
        p.setPen(QPen(outline, 2));
        p.drawRect(current.adjusted(1, 1, -1, -1));
    }
    if (dragFrom_ >= 0 && dragTo_ != dragFrom_) {
        // Onde o quadro vai cair: antes do alvo ao ir para a esquerda, depois dele ao ir para a direita.
        const int x = kNames + (dragTo_ < dragFrom_ ? dragTo_ : dragTo_ + 1) * cell_;
        p.fillRect(QRect(x - 1, 0, 3, gridSize().height()), accent);
    }
}

void TimelinePanel::setPulse(qreal intensity)
{
    intensity = std::clamp(intensity, 0.0, 1.0);
    if (qFuzzyCompare(intensity, pulse_))
        return;
    pulse_ = intensity;
    if (frame_ >= 0)
        grid_->update(headerRect(frame_).united(cellRect(layer_, frame_)).adjusted(-2, -2, 2, 2));
}
