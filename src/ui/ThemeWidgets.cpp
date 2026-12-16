#include "ThemeWidgets.h"

#include <QDockWidget>
#include <QEvent>
#include <QPainter>
#include <QToolButton>
#include <qdrawutil.h>

#include <cmath>
#include <numbers>

namespace {

// Ícone pixel art 12×12 (pixel de 2 px) a partir de 6 linhas de texto.
QIcon pixelIcon(std::initializer_list<const char*> rows, const QColor& color)
{
    QPixmap pm(12, 12);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    int y = 0;
    for (const char* r : rows) {
        for (int x = 0; r[x]; ++x)
            if (r[x] == '#')
                p.fillRect(x * 2, y * 2, 2, 2, color);
        ++y;
    }
    return QIcon(pm);
}

QFont pixelFont(const QString& family, int pixelSize)
{
    QFont f(family);
    f.setPixelSize(pixelSize);
    f.setStyleStrategy(QFont::NoAntialias);
    return f;
}

// Texto com halo de brilho (4 direções) atrás.
void glowText(QPainter& p, const QPoint& pos, const QString& text, const QColor& color, QColor glow)
{
    glow.setAlpha(90);
    p.setPen(glow);
    for (const QPoint& d : {QPoint(-1, 0), QPoint(1, 0), QPoint(0, -1), QPoint(0, 1)})
        p.drawText(pos + d, text);
    p.setPen(color);
    p.drawText(pos, text);
}

} // namespace

qreal pulseIntensity(double seconds, EffectsLevel level)
{
    if (level == EffectsLevel::Off)
        return 1.0;
    return 0.55 + 0.45 * (0.5 + 0.5 * std::sin(2 * std::numbers::pi * seconds / 1.6));
}

// ---------------------------------------------------------------------------------------------

DockTitleBar::DockTitleBar(QDockWidget* dock)
    : QWidget(dock)
    , dock_(dock)
    , floatButton_(new QToolButton(this))
    , closeButton_(new QToolButton(this))
{
    floatButton_->setObjectName(QStringLiteral("floatButton"));
    closeButton_->setObjectName(QStringLiteral("closeButton"));
    floatButton_->setToolTip(tr("Soltar ou prender o painel"));
    closeButton_->setToolTip(tr("Fechar o painel"));
    for (QToolButton* b : {floatButton_, closeButton_}) {
        b->setAutoRaise(true);
        b->setFixedSize(20, 20);
        b->setIconSize(QSize(12, 12));
        b->setFocusPolicy(Qt::NoFocus);
    }
    connect(floatButton_, &QToolButton::clicked, dock_, [this] { dock_->setFloating(!dock_->isFloating()); });
    connect(closeButton_, &QToolButton::clicked, dock_, &QDockWidget::close);
    connect(dock_, &QDockWidget::windowTitleChanged, this, qOverload<>(&QWidget::update));
    dock_->setTitleBarWidget(this);
}

void DockTitleBar::setTheme(const Theme& theme)
{
    theme_ = theme;
    hasTheme_ = true;
    title_ = QPixmap(theme.path(QStringLiteral("title.png")));
    skull_ = theme.titleIcon ? QPixmap(theme.path(QStringLiteral("skull.png"))) : QPixmap();
    const QColor ink = theme.color(QStringLiteral("accent2"));
    floatButton_->setIcon(pixelIcon({"######", "#....#", "#....#", "#....#", "#....#", "######"}, ink));
    closeButton_->setIcon(pixelIcon({"#....#", ".#..#.", "..##..", "..##..", ".#..#.", "#....#"}, ink));
    updateGeometry();
    update();
}

QFont DockTitleBar::titleFont() const
{
    return hasTheme_ ? pixelFont(theme_.headFont, theme_.headSize) : font();
}

QSize DockTitleBar::sizeHint() const
{
    const int h = std::max(28, (hasTheme_ ? theme_.headSize : fontMetrics().height()) + 10);
    return QSize(QFontMetrics(titleFont()).horizontalAdvance(dock_->windowTitle()) + 90, h);
}

QSize DockTitleBar::minimumSizeHint() const
{
    return QSize(60, sizeHint().height());
}

void DockTitleBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QRect r = rect();
    const int slice = hasTheme_ ? theme_.titleSlice : 0;
    if (!title_.isNull() && slice > 0) {
        const QMargins m(slice, slice, slice, slice);
        qDrawBorderPixmap(&p, r, m, title_, title_.rect(), m, QTileRules(Qt::RepeatTile));
    } else {
        p.fillRect(r, palette().color(QPalette::AlternateBase));
    }

    // Botões à direita, centralizados na altura.
    const int by = (r.height() - 20) / 2;
    closeButton_->move(r.width() - 26, by);
    floatButton_->move(r.width() - 48, by);

    int x = 10;
    if (!skull_.isNull()) {
        p.drawPixmap(x, (r.height() - skull_.height()) / 2, skull_);
        x += skull_.width() + 6;
    }
    const QString title = dock_->windowTitle();
    if (title.isEmpty())
        return;
    const QFont f = titleFont();
    p.setFont(f);
    const QFontMetrics fm(f);
    const int baseline = (r.height() + fm.ascent() - fm.descent()) / 2;
    const QColor ink = hasTheme_ ? theme_.color(QStringLiteral("accent2")) : palette().color(QPalette::WindowText);
    const QColor initial = hasTheme_ && theme_.titleInitial.isValid() ? theme_.titleInitial : ink;
    const QString first = title.left(1);
    const int maxWidth = r.width() - x - 56;
    const QString rest = fm.elidedText(title.mid(1), Qt::ElideRight, std::max(0, maxWidth - fm.horizontalAdvance(first)));
    p.setPen(initial);
    p.drawText(QPoint(x, baseline), first);
    p.setPen(ink);
    p.drawText(QPoint(x + fm.horizontalAdvance(first), baseline), rest);
}

// ---------------------------------------------------------------------------------------------

LogoWidget::LogoWidget(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("logo"));
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void LogoWidget::setTheme(const Theme& theme)
{
    theme_ = theme;
    hasTheme_ = true;
    skull_ = QPixmap(theme.path(QStringLiteral("skull.png")));
    updateGeometry();
    update();
}

QFont LogoWidget::logoFont() const
{
    return hasTheme_ ? pixelFont(theme_.headFont, theme_.headSize) : font();
}

QSize LogoWidget::sizeHint() const
{
    const QFontMetrics fm(logoFont());
    const int text = fm.horizontalAdvance(QStringLiteral("ArtLab"));
    return QSize(8 + 8 + 4 + 20 + 6 + text + 6 + 8 + 8, std::max(28, fm.height() + 6));
}

void LogoWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QColor gold = hasTheme_ ? theme_.color(QStringLiteral("accent2")) : QColor(0xff, 0xd2, 0x7a);
    const QColor glow = hasTheme_ ? theme_.color(QStringLiteral("accent")) : QColor(0xf2, 0xa4, 0x3c);
    const int h = height();
    // Tochinha: cabo de 2×8 e chama de 3 pixels de arte.
    auto torch = [&](int x) {
        const int y = h / 2 - 2;
        p.fillRect(x + 2, y, 4, 12, QColor(0x5a, 0x4e, 0x45));
        p.fillRect(x, y - 2, 8, 2, QColor(0x3a, 0x32, 0x2c));
        p.fillRect(x + 2, y - 10, 4, 8, QColor(0xff, 0x7a, 0x1a));
        p.fillRect(x + 2, y - 6, 4, 4, QColor(0xff, 0xb3, 0x47));
        p.fillRect(x + 2, y - 12, 2, 2, QColor(0xff, 0x7a, 0x1a));
    };
    int x = 8;
    torch(x);
    x += 8 + 4;
    if (!skull_.isNull())
        p.drawPixmap(x, (h - skull_.height()) / 2, skull_);
    x += 20 + 6;
    const QFont f = logoFont();
    p.setFont(f);
    const QFontMetrics fm(f);
    const QString name = QStringLiteral("ArtLab");
    glowText(p, QPoint(x, (h + fm.ascent() - fm.descent()) / 2), name, gold, glow);
    x += fm.horizontalAdvance(name) + 6;
    torch(x);
}

// ---------------------------------------------------------------------------------------------

PulseOverlay::PulseOverlay(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("pulseOverlay"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);
    hide();
}

void PulseOverlay::setTarget(QWidget* target)
{
    if (target_)
        target_->removeEventFilter(this);
    target_ = target;
    if (!target_) {
        hide();
        return;
    }
    target_->installEventFilter(this);
    follow();
    show();
    raise();
}

void PulseOverlay::setColor(const QColor& color)
{
    color_ = color;
    update();
}

void PulseOverlay::setIntensity(qreal intensity)
{
    intensity_ = std::clamp(intensity, 0.0, 1.0);
    update();
}

void PulseOverlay::follow()
{
    if (!target_ || !parentWidget())
        return;
    const QPoint topLeft = target_->mapTo(parentWidget(), QPoint(0, 0));
    setGeometry(QRect(topLeft, target_->size()).adjusted(-2, -2, 2, 2));
    raise();
}

bool PulseOverlay::eventFilter(QObject* watched, QEvent* ev)
{
    if (watched == target_) {
        switch (ev->type()) {
        case QEvent::Move:
        case QEvent::Resize:
            follow();
            break;
        case QEvent::Show:
            show();
            follow();
            break;
        case QEvent::Hide:
            hide();
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, ev);
}

void PulseOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QRect r = rect();
    QColor outer = color_;
    outer.setAlphaF(0.35 * intensity_);
    QColor inner = color_;
    inner.setAlphaF(0.4 + 0.6 * intensity_);
    auto frame = [&](const QRect& b, int w, const QColor& c) {
        p.fillRect(QRect(b.left(), b.top(), b.width(), w), c);
        p.fillRect(QRect(b.left(), b.bottom() - w + 1, b.width(), w), c);
        p.fillRect(QRect(b.left(), b.top() + w, w, b.height() - 2 * w), c);
        p.fillRect(QRect(b.right() - w + 1, b.top() + w, w, b.height() - 2 * w), c);
    };
    frame(r, 2, outer);
    frame(r.adjusted(2, 2, -2, -2), 2, inner);
}
