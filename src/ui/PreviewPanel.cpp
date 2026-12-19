#include "PreviewPanel.h"

#include "Composite.h"
#include "Document.h"
#include "PaletteVariants.h"
#include "Playback.h"
#include "Sprite.h"
#include "Tags.h"

#include <QHBoxLayout>
#include <QPaintEvent>
#include <QComboBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace {

const QColor kCheckerLight(0x46, 0x42, 0x4c);
const QColor kCheckerDark(0x3c, 0x38, 0x42);
constexpr int kCheckerCell = 4;
constexpr int kMinScale = 1;
constexpr int kMaxScale = 8;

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

class PreviewView : public QWidget
{
public:
    explicit PreviewView(PreviewPanel* panel)
        : QWidget(panel)
        , panel_(panel)
    {
        setObjectName(QStringLiteral("previewView"));
        setMinimumSize(64, 64);
        setFocusPolicy(Qt::ClickFocus);
    }

protected:
    void paintEvent(QPaintEvent* ev) override
    {
        QPainter p(this);
        panel_->paintView(p, ev->rect());
    }

private:
    PreviewPanel* panel_;
};

PreviewPanel::PreviewPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    view_ = new PreviewView(this);
    layout->addWidget(view_, 1);

    auto* row = new QHBoxLayout;
    playButton_ = new QPushButton(tr("Pausar"), this);
    playButton_->setObjectName(QStringLiteral("previewPlayButton"));
    playButton_->setCheckable(true);
    playButton_->setToolTip(tr("Tocar ou pausar a prévia"));
    scaleSpin_ = new QSpinBox(this);
    scaleSpin_->setObjectName(QStringLiteral("previewScaleSpin"));
    scaleSpin_->setRange(kMinScale, kMaxScale);
    scaleSpin_->setPrefix(tr("Escala "));
    scaleSpin_->setSuffix(QStringLiteral("×"));
    scaleSpin_->setValue(scale_);
    tagCombo_ = new QComboBox(this);
    tagCombo_->setObjectName(QStringLiteral("previewTagCombo"));
    tagCombo_->setToolTip(tr("Tocar todos os quadros ou só uma tag"));
    tagCombo_->addItem(tr("Tudo"));
    row->addWidget(playButton_);
    row->addWidget(scaleSpin_);
    row->addWidget(tagCombo_, 1);
    row->addStretch(1);
    layout->addLayout(row);

    connect(playButton_, &QPushButton::clicked, this, [this](bool on) { on ? player_.play() : player_.pause(); });
    connect(&player_, &AnimationPlayer::playingChanged, this, [this](bool on) {
        const QSignalBlocker block(playButton_);
        playButton_->setChecked(on);
        playButton_->setText(on ? tr("Pausar") : tr("Tocar"));
    });
    connect(&player_, &AnimationPlayer::frameChanged, view_, qOverload<>(&QWidget::update));
    connect(scaleSpin_, &QSpinBox::valueChanged, this, &PreviewPanel::setScale);
    connect(tagCombo_, &QComboBox::currentIndexChanged, this, [this](int item) {
        if (item - 1 != tag_)
            setTag(item - 1);
    });
}

void PreviewPanel::setDocument(Document* doc)
{
    if (doc_)
        disconnect(doc_, nullptr, this, nullptr);
    doc_ = doc;
    player_.pause();
    invalidateAll(); // também ajusta as durações do player
    player_.setFrame(0);
    if (doc_) {
        connect(doc_, &Document::pixelsChanged, this, [this](int, int frame, const QRect&) {
            if (frame >= 0 && frame < cache_.size())
                cache_[frame] = QImage();
            if (frame == shownFrame())
                view_->update();
        });
        connect(doc_, &Document::layersChanged, this, &PreviewPanel::invalidateAll);
        connect(doc_, &Document::framesChanged, this, &PreviewPanel::invalidateAll);
        player_.play();
    }
    view_->update();
}

void PreviewPanel::setScale(int s)
{
    s = std::clamp(s, kMinScale, kMaxScale);
    if (s == scale_ && scaleSpin_->value() == s)
        return;
    scale_ = s;
    const QSignalBlocker block(scaleSpin_);
    scaleSpin_->setValue(s);
    view_->update();
}

void PreviewPanel::invalidateAll()
{
    cache_ = QList<QImage>(doc_ ? doc_->sprite().frameCount() : 0);
    syncTags();
    rebuildSequence();
    view_->update();
}

void PreviewPanel::setTag(int index)
{
    const int count = doc_ ? int(doc_->sprite().tags().size()) : 0;
    tag_ = index >= 0 && index < count ? index : -1;
    tagName_ = tag_ >= 0 ? doc_->sprite().tags()[size_t(tag_)].name : QString();
    {
        const QSignalBlocker block(tagCombo_);
        tagCombo_->setCurrentIndex(tag_ + 1);
    }
    rebuildSequence();
    player_.setFrame(0);
    view_->update();
}

// Lista "Tudo" + as tags e reencontra a escolhida pelo nome.
void PreviewPanel::syncTags()
{
    const std::vector<FrameTag> tags = doc_ ? doc_->sprite().tags() : std::vector<FrameTag>();
    tag_ = -1;
    for (int i = 0; i < int(tags.size()) && !tagName_.isEmpty(); ++i)
        if (tags[size_t(i)].name == tagName_)
            tag_ = i;
    if (tag_ < 0)
        tagName_.clear();
    const QSignalBlocker block(tagCombo_);
    tagCombo_->clear();
    tagCombo_->addItem(tr("Tudo"));
    for (const FrameTag& t : tags)
        tagCombo_->addItem(t.name);
    tagCombo_->setCurrentIndex(tag_ + 1);
}

void PreviewPanel::rebuildSequence()
{
    sequence_.clear();
    if (doc_ && tag_ >= 0) {
        sequence_ = tagSequence(doc_->sprite().tags()[size_t(tag_)]);
    } else {
        for (int f = 0; doc_ && f < doc_->sprite().frameCount(); ++f)
            sequence_.append(f);
    }
    QList<int> durations;
    for (int f : sequence_)
        durations.append(doc_->sprite().frame(f).durationMs);
    player_.setDurations(durations);
}

const QImage& PreviewPanel::frameImage(int frame)
{
    QImage& img = cache_[frame];
    if (img.isNull()) {
        img = compositeFrame(doc_->sprite(), frame);
        const auto& variants = doc_->sprite().paletteVariants();
        if (paletteVariant_ >= 0 && paletteVariant_ < int(variants.size()))
            img = applyPaletteVariant(img, variants[size_t(paletteVariant_)]);
    }
    return img;
}

void PreviewPanel::setPaletteVariant(int index)
{
    if (index == paletteVariant_)
        return;
    paletteVariant_ = index;
    cache_ = QList<QImage>(cache_.size()); // sem mexer na reprodução
    view_->update();
}

void PreviewPanel::paintView(QPainter& p, const QRect& area)
{
    p.fillRect(area, palette().color(QPalette::Base));
    const int frame = shownFrame();
    if (!doc_ || sequence_.isEmpty() || frame < 0 || frame >= cache_.size())
        return;
    const QSize size = doc_->sprite().size() * scale_;
    const QRect target(QPoint((view_->width() - size.width()) / 2, (view_->height() - size.height()) / 2), size);
    p.setBrushOrigin(target.topLeft());
    p.fillRect(target, checkerBrush());
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(target, frameImage(frame));
}
