#include "TouchShell.h"

#include "UiMode.h"

#include <QAction>
#include <QBoxLayout>
#include <QEvent>
#include <QFrame>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QScrollArea>
#include <QScroller>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>

#include <algorithm>

namespace {

constexpr int kBar = kTouchTarget + kTouchSpacing;          // faixa com um botão: 56
constexpr int kColumn = kTouchTarget + 2 * kTouchSpacing;   // coluna com um botão: 64
constexpr int kPaletteStrip = 72;                           // faixa da paleta (Em pé)
constexpr int kPaletteColumn = 128;                         // coluna da paleta (Deitado)
constexpr int kIconScale = 3;                               // ícones 12×12 → 36×36

// Ícones da barra de cima e da paleta, em pixel art 12×12 ('#' = cor do texto do tema).
const char* const kMenuArt[] = {
    "............", "............", ".##########.", ".##########.", "............", ".##########.",
    ".##########.", "............", ".##########.", ".##########.", "............", "............"};
const char* const kUndoArt[] = {
    "............", "....#.......", "...##.......", "..########..", "...##.....#.", "....#......#",
    "...........#", "...........#", "..........#.", ".....#####..", "............", "............"};
const char* const kPlayArt[] = {
    "............", "..#.........", "..###.......", "..#####.....", "..#######...", "..#########.",
    "..#######...", "..#####.....", "..###.......", "..#.........", "............", "............"};
const char* const kSwapArt[] = {
    "............", ".......#....", ".......##...", ".##########.", ".......##...", ".......#....",
    "....#.......", "...##.......", ".##########.", "...##.......", "....#.......", "............"};

QIcon pixelIcon(const char* const* art, bool mirrored, QColor color)
{
    QImage image(12, 12, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    for (int y = 0; y < 12; ++y)
        for (int x = 0; x < 12; ++x)
            if (art[y][x] == '#')
                image.setPixel(mirrored ? 11 - x : x, y, color.rgba());
    QIcon icon;
    icon.addPixmap(QPixmap::fromImage(image.scaled(12 * kIconScale, 12 * kIconScale)));
    QColor dim = color;
    dim.setAlpha(90);
    QImage disabled = image;
    for (int y = 0; y < 12; ++y)
        for (int x = 0; x < 12; ++x)
            if (qAlpha(disabled.pixel(x, y)))
                disabled.setPixel(x, y, dim.rgba());
    icon.addPixmap(QPixmap::fromImage(disabled.scaled(12 * kIconScale, 12 * kIconScale)), QIcon::Disabled);
    return icon;
}

// Rolagem com o dedo nas faixas (só no Android: no desktop o mouse e a roda já rolam).
void enableKineticScroll(QScrollArea* area)
{
    if (isAndroid())
        QScroller::grabGesture(area->viewport(), QScroller::LeftMouseButtonGesture);
}

} // namespace

TouchShell::TouchShell(const TouchShellParts& parts, QWidget* parent)
    : QWidget(parent)
    , parts_(parts)
{
    // Barra de cima.
    topbar_ = new QWidget(this);
    topbar_->setObjectName(QStringLiteral("touch-topbar"));
    topbar_->setAutoFillBackground(true);
    auto* top = new QHBoxLayout(topbar_);
    top->setContentsMargins(kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2);
    top->setSpacing(kTouchSpacing / 2);
    if (parts_.menu)
        top->addWidget(iconButton(parts_.menu, kMenuArt, false, topbar_));
    title_ = new QLabel(topbar_);
    title_->setObjectName(QStringLiteral("touch-title"));
    title_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    top->addWidget(title_, 1);
    if (parts_.undo)
        top->addWidget(iconButton(parts_.undo, kUndoArt, false, topbar_));
    if (parts_.redo)
        top->addWidget(iconButton(parts_.redo, kUndoArt, true, topbar_));
    if (parts_.play)
        top->addWidget(iconButton(parts_.play, kPlayArt, false, topbar_));

    // Canvas.
    if (parts_.canvas)
        parts_.canvas->setParent(this);

    // Ferramentas e barra de contexto: faixas que rolam.
    tools_ = strip("touch-tools", parts_.tools, &toolsLayout_);
    QBoxLayout* contextLayout = nullptr;
    context_ = strip("touch-context", parts_.context, &contextLayout);
    context_->setAutoFillBackground(true);
    context_->hide();

    // Paleta (rola se não couber) e ⇄.
    paletteArea_ = new QWidget(this);
    paletteArea_->setObjectName(QStringLiteral("touch-palette"));
    paletteArea_->setAutoFillBackground(true);
    paletteLayout_ = new QBoxLayout(QBoxLayout::LeftToRight, paletteArea_);
    paletteLayout_->setContentsMargins(kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2);
    paletteLayout_->setSpacing(kTouchSpacing / 2);
    paletteScroll_ = new QScrollArea(paletteArea_);
    paletteScroll_->setFrameShape(QFrame::NoFrame);
    paletteScroll_->setWidgetResizable(true);
    paletteScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    if (parts_.palette)
        paletteScroll_->setWidget(parts_.palette);
    enableKineticScroll(paletteScroll_);
    paletteLayout_->addWidget(paletteScroll_, 1);
    if (parts_.swapColors)
        paletteLayout_->addWidget(iconButton(parts_.swapColors, kSwapArt, false, paletteArea_), 0, Qt::AlignCenter);

    // Abas dos painéis.
    tabs_ = new QWidget(this);
    tabs_->setObjectName(QStringLiteral("touch-tabs"));
    tabs_->setAutoFillBackground(true);
    auto* tabsLayout = new QHBoxLayout(tabs_);
    tabsLayout->setContentsMargins(kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2);
    tabsLayout->setSpacing(kTouchSpacing / 2);
    stack_ = new QStackedWidget;
    for (int i = 0; i < parts_.panels.size(); ++i) {
        auto* tab = new QToolButton(tabs_);
        tab->setText(parts_.panels.at(i).first);
        tab->setCheckable(true);
        tab->setMinimumSize(kTouchTarget, kTouchTarget);
        tab->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(tab, &QToolButton::clicked, this, [this, i] { tabClicked(i); });
        tabsLayout->addWidget(tab);
        tabButtons_ << tab;
        stack_->addWidget(parts_.panels.at(i).second);
    }

    // Painel por cima do canvas (Em pé, Deitado) e coluna do tablet.
    sheet_ = new QFrame(this);
    sheet_->setObjectName(QStringLiteral("touch-sheet"));
    sheet_->setFrameShape(QFrame::StyledPanel);
    sheet_->setAutoFillBackground(true);
    sheet_->hide();
    side_ = new QFrame(this);
    side_->setObjectName(QStringLiteral("touch-side"));
    side_->setFrameShape(QFrame::StyledPanel);
    side_->setAutoFillBackground(true);
    side_->hide();
    stack_->setParent(sheet_);

    // Aviso do zoom.
    zoom_ = new QLabel(this);
    zoom_->setObjectName(QStringLiteral("touch-zoom"));
    zoom_->setAlignment(Qt::AlignCenter);
    zoom_->setAutoFillBackground(true);
    zoom_->setMargin(kTouchSpacing);
    zoom_->setAttribute(Qt::WA_TransparentForMouseEvents);
    zoom_->hide();
    zoomTimer_ = new QTimer(this);
    zoomTimer_->setSingleShot(true);
    zoomTimer_->setInterval(1000);
    connect(zoomTimer_, &QTimer::timeout, zoom_, &QWidget::hide);

    arrange(TouchLayout::Portrait);
    updateTabs();
}

QToolButton* TouchShell::actionButton(QAction* action, QWidget* parent)
{
    auto* b = new QToolButton(parent);
    b->setDefaultAction(action);
    b->setIconSize(QSize(32, 32));
    b->setToolButtonStyle(action->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
    connect(action, &QAction::changed, b, [b, action] {
        b->setToolButtonStyle(action->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
    });
    b->setMinimumSize(kTouchTarget, kTouchTarget);
    b->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    b->setFixedHeight(kTouchTarget);
    return b;
}

QToolButton* TouchShell::iconButton(QAction* action, const char* const* art, bool mirrored, QWidget* parent)
{
    // Botão próprio (não setDefaultAction): o texto da ação ("Desfazer Pintar") vira só a dica.
    auto* b = new QToolButton(parent);
    b->setToolButtonStyle(Qt::ToolButtonIconOnly);
    b->setIconSize(QSize(12 * kIconScale, 12 * kIconScale));
    b->setFixedSize(kTouchTarget, kTouchTarget);
    const auto sync = [b, action] {
        b->setEnabled(action->isEnabled());
        b->setToolTip(action->text());
        b->setAccessibleName(action->text());
    };
    sync();
    connect(action, &QAction::changed, b, sync);
    connect(b, &QToolButton::clicked, action, &QAction::trigger);
    iconButtons_.append({b, {art, mirrored}});
    b->setIcon(pixelIcon(art, mirrored, palette().color(QPalette::ButtonText)));
    return b;
}

QScrollArea* TouchShell::strip(const char* name, const QList<QAction*>& actions, QBoxLayout** layout)
{
    auto* area = new QScrollArea(this);
    area->setObjectName(QLatin1String(name));
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget;
    auto* box = new QBoxLayout(QBoxLayout::LeftToRight, content);
    box->setContentsMargins(kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2, kTouchSpacing / 2);
    box->setSpacing(kTouchSpacing);
    for (QAction* a : actions)
        box->addWidget(actionButton(a, content));
    box->addStretch(1);
    area->setWidget(content);
    enableKineticScroll(area);
    *layout = box;
    return area;
}

void TouchShell::refreshIcons()
{
    const QColor color = palette().color(QPalette::ButtonText);
    for (const auto& [button, art] : std::as_const(iconButtons_))
        button->setIcon(pixelIcon(art.first, art.second, color));
}

void TouchShell::changeEvent(QEvent* ev)
{
    if (ev->type() == QEvent::PaletteChange || ev->type() == QEvent::StyleChange)
        refreshIcons(); // tema novo: ícones na cor do texto do tema
    QWidget::changeEvent(ev);
}

void TouchShell::setTitle(const QString& title)
{
    title_->setText(title);
    title_->setToolTip(title);
}

void TouchShell::setContextVisible(bool visible)
{
    if (visible == contextVisible_)
        return;
    contextVisible_ = visible;
    context_->setVisible(visible);
    place();
}

int TouchShell::openPanelIndex() const
{
    return layout_ == TouchLayout::Tablet ? tabIndex_ : openIndex_;
}

void TouchShell::openPanel(int index)
{
    if (index >= parts_.panels.size())
        return;
    if (index >= 0) {
        tabIndex_ = index;
        stack_->setCurrentIndex(index);
    }
    if (layout_ != TouchLayout::Tablet) {
        // No Tablet a aba só troca: girar para Em pé depois não abre um painel por cima do canvas.
        openIndex_ = index;
        sheet_->setVisible(index >= 0);
    }
    place();
    updateTabs();
}

bool TouchShell::handleBack()
{
    if (layout_ == TouchLayout::Tablet || openIndex_ < 0)
        return false;
    openPanel(-1);
    return true;
}

void TouchShell::tabClicked(int index)
{
    if (layout_ != TouchLayout::Tablet && index == openIndex_)
        openPanel(-1); // tocar na aba aberta fecha
    else
        openPanel(index);
}

void TouchShell::updateTabs()
{
    const int current = openPanelIndex();
    for (int i = 0; i < tabButtons_.size(); ++i)
        tabButtons_.at(i)->setChecked(i == current);
}

void TouchShell::showZoom(int zoom)
{
    zoom_->setText(QStringLiteral("%1%").arg(zoom * 100));
    zoom_->adjustSize();
    place();
    zoom_->show();
    zoom_->raise();
    zoomTimer_->start();
}

void TouchShell::resizeEvent(QResizeEvent* ev)
{
    QWidget::resizeEvent(ev);
    const TouchLayout layout = chooseTouchLayout(size());
    if (layout != layout_)
        arrange(layout);
    place();
}

void TouchShell::showEvent(QShowEvent* ev)
{
    QWidget::showEvent(ev);
    place();
}

void TouchShell::arrange(TouchLayout layout)
{
    layout_ = layout;
    const bool tablet = layout == TouchLayout::Tablet;
    QWidget* panelsParent = tablet ? static_cast<QWidget*>(side_) : this;
    for (QWidget* w : {paletteArea_, tabs_}) {
        if (w->parentWidget() != panelsParent) {
            w->setParent(panelsParent);
            w->show();
        }
    }
    QWidget* stackParent = tablet ? static_cast<QWidget*>(side_) : sheet_;
    if (stack_->parentWidget() != stackParent) {
        stack_->setParent(stackParent);
        stack_->show();
    }
    side_->setVisible(tablet);
    sheet_->setVisible(!tablet && openIndex_ >= 0);

    const bool row = layout == TouchLayout::Portrait;
    toolsLayout_->setDirection(row ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    paletteLayout_->setDirection(layout == TouchLayout::Landscape ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    paletteScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    updateTabs();
}

void TouchShell::place()
{
    const int w = width();
    const int h = height();
    QRect canvas, sheet;
    switch (layout_) {
    case TouchLayout::Portrait: {
        topbar_->setGeometry(0, 0, w, kBar);
        tabs_->setGeometry(0, h - kBar, w, kBar);
        int y = h - kBar;
        tools_->setGeometry(0, y - kBar, w, kBar);
        y -= kBar;
        if (contextVisible_) {
            context_->setGeometry(0, y - kBar, w, kBar);
            y -= kBar;
        }
        paletteArea_->setGeometry(0, y - kPaletteStrip, w, kPaletteStrip);
        y -= kPaletteStrip;
        canvas = QRect(0, kBar, w, std::max(0, y - kBar));
        const int tabsTop = h - kBar;
        const int sheetH = std::min({int(0.6 * h), std::max(int(0.4 * h), stack_->sizeHint().height()), tabsTop - kBar});
        sheet = QRect(0, tabsTop - sheetH, w, std::max(0, sheetH));
        break;
    }
    case TouchLayout::Landscape: {
        const int right = w - kPaletteColumn;
        paletteArea_->setGeometry(right, 0, kPaletteColumn, h);
        topbar_->setGeometry(0, 0, right, kBar);
        tools_->setGeometry(0, kBar, kColumn, h - kBar);
        tabs_->setGeometry(kColumn, h - kBar, right - kColumn, kBar);
        int y = h - kBar;
        if (contextVisible_) {
            context_->setGeometry(kColumn, y - kBar, right - kColumn, kBar);
            y -= kBar;
        }
        canvas = QRect(kColumn, kBar, std::max(0, right - kColumn), std::max(0, y - kBar));
        const int sheetW = std::min({int(0.5 * w), std::max(int(0.35 * w), stack_->sizeHint().width()), right - kColumn});
        sheet = QRect(right - sheetW, kBar, std::max(0, sheetW), std::max(0, h - 2 * kBar));
        break;
    }
    case TouchLayout::Tablet: {
        const int sideW = std::clamp(int(w * 0.28), 280, 360);
        const int right = w - sideW;
        side_->setGeometry(right, 0, sideW, h);
        topbar_->setGeometry(0, 0, right, kBar);
        tools_->setGeometry(0, kBar, kColumn, h - kBar);
        int y = h;
        if (contextVisible_) {
            context_->setGeometry(kColumn, y - kBar, right - kColumn, kBar);
            y -= kBar;
        }
        canvas = QRect(kColumn, kBar, std::max(0, right - kColumn), std::max(0, y - kBar));
        const int paletteH = std::clamp(int(h * 0.3), 160, 280);
        paletteArea_->setGeometry(0, 0, sideW, paletteH);
        tabs_->setGeometry(0, paletteH, sideW, kBar);
        stack_->setGeometry(0, paletteH + kBar, sideW, std::max(0, h - paletteH - kBar));
        break;
    }
    }
    if (parts_.canvas) {
        parts_.canvas->setGeometry(canvas);
        parts_.canvas->lower();
    }
    if (layout_ != TouchLayout::Tablet) {
        sheet_->setGeometry(sheet);
        stack_->setGeometry(sheet_->rect().adjusted(kTouchSpacing / 2, kTouchSpacing / 2, -kTouchSpacing / 2,
                                                    -kTouchSpacing / 2));
        sheet_->raise();
    }
    zoom_->move(canvas.center().x() - zoom_->width() / 2, canvas.top() + 2 * kTouchSpacing);
    zoom_->raise();
}
