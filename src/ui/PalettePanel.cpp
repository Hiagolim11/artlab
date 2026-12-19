#include "PalettePanel.h"

#include "Document.h"
#include "PaletteOps.h"
#include "Sprite.h"
#include "TouchColorDialog.h"
#include "TouchLayout.h"
#include "UiMode.h"

#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

// Grade de cores desenhada à mão; repassa o mouse para o painel.
class PaletteGrid : public QWidget
{
public:
    explicit PaletteGrid(PalettePanel* panel)
        : QWidget(panel)
        , panel_(panel)
    {
        setObjectName(QStringLiteral("paletteGrid"));
        setMouseTracking(false);
    }

    void relayout()
    {
        const int cols = std::max(1, width() / panel_->cellSize());
        const int rows = (panel_->colorCount() + cols - 1) / cols;
        setMinimumHeight(std::max(rows, 1) * panel_->cellSize());
        update();
    }

protected:
    void resizeEvent(QResizeEvent* ev) override
    {
        QWidget::resizeEvent(ev);
        relayout();
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const int n = panel_->colorCount();
        const QList<QRgb>& colors = panel_->doc_->sprite().palette().colors();
        for (int i = 0; i < n; ++i) {
            const QRect r = panel_->cellRect(i);
            const QRgb c = colors.at(i);
            if (qAlpha(c) < 255) {
                // Xadrez para mostrar a transparência.
                const int h = panel_->cellSize() / 2;
                p.fillRect(r, QColor(0x46, 0x42, 0x4c));
                p.fillRect(QRect(r.topLeft(), QSize(h, h)), QColor(0x3c, 0x38, 0x42));
                p.fillRect(QRect(r.topLeft() + QPoint(h, h), QSize(h, h)), QColor(0x3c, 0x38, 0x42));
            }
            p.fillRect(r, QColor::fromRgba(c));
        }
        if (panel_->selected_ >= 0 && panel_->selected_ < n) {
            const QRect r = panel_->cellRect(panel_->selected_);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::black, 0));
            p.drawRect(r.adjusted(0, 0, -1, -1));
            p.setPen(QPen(Qt::white, 0));
            p.drawRect(r.adjusted(1, 1, -2, -2));
        }
    }

    void mousePressEvent(QMouseEvent* ev) override
    {
        pressed_ = panel_->indexAt(ev->position().toPoint());
        if (pressed_ >= 0)
            panel_->cellPressed(pressed_, ev->button());
        pressButton_ = ev->button();
    }

    void mouseReleaseEvent(QMouseEvent* ev) override
    {
        if (ev->button() == Qt::LeftButton && pressButton_ == Qt::LeftButton && pressed_ >= 0) {
            const int target = panel_->indexAt(ev->position().toPoint());
            if (target >= 0 && target != pressed_)
                panel_->cellDropped(pressed_, target);
        }
        pressed_ = -1;
        pressButton_ = Qt::NoButton;
    }

    void mouseDoubleClickEvent(QMouseEvent* ev) override
    {
        const int index = panel_->indexAt(ev->position().toPoint());
        if (ev->button() == Qt::LeftButton && index >= 0)
            panel_->cellDoubleClicked(index);
        pressed_ = -1; // o soltar que vem depois não é arrasto
    }

private:
    PalettePanel* panel_;
    int pressed_ = -1;
    Qt::MouseButton pressButton_ = Qt::NoButton;
};

PalettePanel::PalettePanel(QWidget* parent)
    : QWidget(parent)
{
    if (touchUi())
        cell_ = kTouchPaletteCell;
    askColor = [this](QRgb c) { return pickColor(c, this, tr("Editar cor")); };

    grid_ = new PaletteGrid(this);
    auto* scroll = new QScrollArea(this);
    scroll->setWidget(grid_);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);

    addButton_ = new QPushButton(tr("Adicionar"), this);
    addButton_->setObjectName(QStringLiteral("addColorButton"));
    addButton_->setToolTip(tr("Adicionar cor"));
    removeButton_ = new QPushButton(tr("Remover"), this);
    removeButton_->setObjectName(QStringLiteral("removeColorButton"));
    removeButton_->setToolTip(tr("Remover cor"));
    connect(addButton_, &QPushButton::clicked, this, &PalettePanel::addColor);
    connect(removeButton_, &QPushButton::clicked, this, &PalettePanel::removeColor);
    rampButton_ = new QPushButton(tr("Rampa…"), this);
    rampButton_->setObjectName(QStringLiteral("rampButton"));
    rampButton_->setToolTip(tr("Gerar uma rampa de cores a partir da cor principal"));
    connect(rampButton_, &QPushButton::clicked, this, &PalettePanel::rampRequested);

    buttonsLayout_ = new QBoxLayout(QBoxLayout::LeftToRight);
    buttonsLayout_->addWidget(addButton_);
    buttonsLayout_->addWidget(removeButton_);
    buttonsLayout_->addWidget(rampButton_);
    layout_ = new QBoxLayout(QBoxLayout::TopToBottom, this);
    layout_->setContentsMargins(4, 4, 4, 4);
    layout_->addWidget(scroll, 1);
    layout_->addLayout(buttonsLayout_);
    layout_->setAlignment(buttonsLayout_, Qt::AlignCenter); // + e − juntos, mesmo numa área alta
    if (touchUi()) {
        // A faixa da TouchShell já tem margem; "+" e "−" curtos (ver resizeEvent).
        layout_->setContentsMargins(0, 0, 0, 0);
        addButton_->setText(QStringLiteral("+"));
        removeButton_->setText(QStringLiteral("−"));
        for (QPushButton* b : {addButton_, removeButton_})
            b->setAccessibleName(b->toolTip());
        rampButton_->hide();
        arrangeTouchButtons(false);
    }

    refresh();
}

void PalettePanel::resizeEvent(QResizeEvent* ev)
{
    QWidget::resizeEvent(ev);
    if (!touchUi())
        return;
    // Mais largo que alto (faixa do celular em pé): botões empilhados ao lado das cores; coluna estreita:
    // botões embaixo. Pela proporção, não por uma altura mínima: a área rolável dá ao painel a altura
    // mínima do arranjo atual, e "alto demais" prendia os botões embaixo, fora da faixa.
    arrangeTouchButtons(width() > height());
}

void PalettePanel::arrangeTouchButtons(bool beside)
{
    layout_->setDirection(beside ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    buttonsLayout_->setDirection(beside ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    buttonsLayout_->setSpacing(beside ? 0 : kTouchSpacing);
    // Ao lado: duas alturas de célula (as duas linhas da faixa); embaixo: alvos de toque inteiros.
    const QSize size = beside ? QSize(kTouchTarget - kTouchSpacing, kTouchPaletteCell) : QSize(kTouchTarget, kTouchTarget);
    for (QPushButton* b : {addButton_, removeButton_})
        b->setFixedSize(size);
}

void PalettePanel::setDocument(Document* doc)
{
    if (doc_)
        disconnect(doc_, nullptr, this, nullptr);
    doc_ = doc;
    selected_ = -1;
    if (doc_)
        connect(doc_, &Document::paletteChanged, this, &PalettePanel::refresh);
    refresh();
}

void PalettePanel::setCurrentColor(QRgb c)
{
    current_ = c;
}

int PalettePanel::colorCount() const
{
    return doc_ ? int(doc_->sprite().palette().colors().size()) : 0;
}

int PalettePanel::columns() const
{
    return std::max(1, grid_->width() / cell_);
}

QRect PalettePanel::cellRect(int index) const
{
    if (index < 0 || index >= colorCount())
        return QRect();
    const int cols = columns();
    return QRect((index % cols) * cell_, (index / cols) * cell_, cell_, cell_);
}

int PalettePanel::indexAt(QPoint pos) const
{
    if (pos.x() < 0 || pos.y() < 0)
        return -1;
    const int col = pos.x() / cell_;
    const int cols = columns();
    if (col >= cols)
        return -1;
    const int index = (pos.y() / cell_) * cols + col;
    return index < colorCount() ? index : -1;
}

void PalettePanel::refresh()
{
    const int n = colorCount();
    if (selected_ >= n)
        selected_ = n - 1;
    addButton_->setEnabled(doc_ && n < kMaxPaletteColors);
    removeButton_->setEnabled(doc_ && selected_ >= 0);
    rampButton_->setEnabled(doc_ && n < kMaxPaletteColors);
    grid_->relayout();
}

void PalettePanel::cellPressed(int index, Qt::MouseButton button)
{
    if (button != Qt::LeftButton && button != Qt::RightButton)
        return;
    selected_ = index;
    refresh();
    emit colorClicked(doc_->sprite().palette().colors().at(index), button == Qt::LeftButton);
}

void PalettePanel::cellDropped(int from, int to)
{
    QList<QRgb> colors = doc_->sprite().palette().colors();
    colors.move(from, to);
    if (setPaletteColors(*doc_, colors, tr("Mover cor"))) {
        selected_ = to;
        refresh();
    }
}

void PalettePanel::cellDoubleClicked(int index)
{
    if (!askColor)
        return;
    QList<QRgb> colors = doc_->sprite().palette().colors();
    const auto chosen = askColor(colors.at(index));
    if (!chosen || !doc_ || index >= colorCount())
        return;
    colors[index] = *chosen;
    setPaletteColors(*doc_, colors, tr("Editar cor"));
}

void PalettePanel::addColor()
{
    if (!doc_)
        return;
    QList<QRgb> colors = doc_->sprite().palette().colors();
    colors.append(current_);
    if (setPaletteColors(*doc_, colors, tr("Adicionar cor"))) {
        selected_ = int(colors.size()) - 1;
        refresh();
    }
}

void PalettePanel::removeColor()
{
    if (!doc_ || selected_ < 0 || selected_ >= colorCount())
        return;
    QList<QRgb> colors = doc_->sprite().palette().colors();
    colors.removeAt(selected_);
    setPaletteColors(*doc_, colors, tr("Remover cor"));
}
