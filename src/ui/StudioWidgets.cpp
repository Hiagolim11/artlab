#include "StudioWidgets.h"

#include <QPainter>
#include <QPixmap>

#include <algorithm>

namespace {

QBrush checkerBrush()
{
    constexpr int cell = 6;
    QPixmap tile(cell * 2, cell * 2);
    tile.fill(QColor(0x5a, 0x55, 0x60));
    QPainter p(&tile);
    p.fillRect(cell, 0, cell, cell, QColor(0x3c, 0x38, 0x42));
    p.fillRect(0, cell, cell, cell, QColor(0x3c, 0x38, 0x42));
    return QBrush(tile);
}

QPixmap thumbnail(const QImage& img, int side)
{
    QPixmap pm(side, side);
    pm.fill(Qt::transparent);
    if (img.isNull())
        return pm;
    const int scale = std::max(1, std::min(side / std::max(1, img.width()), side / std::max(1, img.height())));
    QImage shown = img;
    QSize size = img.size() * scale;
    if (size.width() > side || size.height() > side)
        size = img.size().scaled(side, side, Qt::KeepAspectRatio);
    QPainter p(&pm);
    p.drawImage(QRect(QPoint((side - size.width()) / 2, (side - size.height()) / 2), size), shown);
    return pm;
}

} // namespace

StudioPreview::StudioPreview(QWidget* parent)
    : QWidget(parent)
{
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (frames_.size() < 2)
            return;
        index_ = (index_ + 1) % int(frames_.size());
        update();
    });
}

void StudioPreview::setFrames(std::vector<QImage> frames, int frameMs)
{
    frames_ = std::move(frames);
    index_ = 0;
    timer_.stop();
    if (frames_.size() > 1)
        timer_.start(std::max(10, frameMs));
    update();
}

void StudioPreview::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), palette().color(QPalette::Base));
    if (frames_.empty() || frames_[size_t(index_)].isNull())
        return;
    const QImage& img = frames_[size_t(index_)];
    const QRect area = rect().adjusted(6, 6, -6, -6);
    int scale = std::min(area.width() / img.width(), area.height() / img.height());
    QSize size = img.size() * std::max(1, scale);
    if (scale < 1)
        size = img.size().scaled(area.size(), Qt::KeepAspectRatio);
    const QRect target(area.left() + (area.width() - size.width()) / 2, area.top() + (area.height() - size.height()) / 2,
                       size.width(), size.height());
    p.fillRect(target, checkerBrush());
    p.drawImage(target, img);
}

TakesList::TakesList(QWidget* parent)
    : QListWidget(parent)
{
    setViewMode(QListView::IconMode);
    setFlow(QListView::LeftToRight);
    setWrapping(false);
    setMovement(QListView::Static);
    setIconSize(QSize(56, 56));
    setGridSize(QSize(150, 96));
    setSelectionMode(QAbstractItemView::SingleSelection);
    setMinimumHeight(110);
    setMaximumHeight(130);
}

QString TakesList::label(const StudioTake& take)
{
    return QStringLiteral("%1 · %2 · %3q").arg(take.name, take.source).arg(take.frames.size());
}

void TakesList::setTakes(const std::vector<StudioTake>& takes, int select)
{
    const QSignalBlocker block(this);
    clear();
    for (const StudioTake& t : takes) {
        auto* item = new QListWidgetItem(QIcon(thumbnail(t.frames.empty() ? QImage() : t.frames.front(), 56)), label(t));
        QString tip = label(t);
        if (t.charged)
            tip += tr("\nCobrado: %1 geração(ões)").arg(*t.charged);
        item->setToolTip(tip);
        addItem(item);
    }
    if (select >= 0 && select < count())
        setCurrentRow(select);
}
