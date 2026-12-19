#include "PaletteVariantsDialog.h"

#include "DialogPresentation.h"
#include "TouchColorDialog.h"

#include <QColor>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QPushButton* smallButton(const QString& text, const char* name, const QString& tip, QWidget* parent)
{
    auto* b = new QPushButton(text, parent);
    b->setObjectName(QLatin1String(name));
    b->setAutoDefault(false);
    b->setToolTip(tip);
    return b;
}

// Célula com a cor de fundo e o código dela, em texto claro ou escuro conforme a cor.
QTableWidgetItem* colorItem(QRgb color, bool changed)
{
    const QColor c = QColor::fromRgba(color);
    QString text = c.name(QColor::HexRgb);
    if (qAlpha(color) < 255)
        text += QStringLiteral(" (%1%)").arg(qRound(qAlpha(color) * 100 / 255.0));
    auto* item = new QTableWidgetItem(text);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    item->setBackground(c);
    item->setForeground(c.lightness() > 140 || qAlpha(color) < 128 ? Qt::black : Qt::white);
    if (changed) {
        QFont font = item->font();
        font.setBold(true);
        item->setFont(font);
    }
    return item;
}

// A célula escolhida ganha moldura em vez do realce do tema, que cobriria a cor.
class SwatchDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem plain(option);
        const bool selected = plain.state & QStyle::State_Selected;
        plain.state &= ~(QStyle::State_Selected | QStyle::State_HasFocus);
        QStyledItemDelegate::paint(painter, plain, index);
        if (!selected)
            return;
        painter->save();
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(Qt::black, 3));
        painter->drawRect(QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5));
        painter->setPen(QPen(Qt::white, 1));
        painter->drawRect(QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5));
        painter->restore();
    }
};

} // namespace

PaletteVariantsDialog::PaletteVariantsDialog(const std::vector<PaletteVariant>& variants,
                                             const QList<QRgb>& palette, int current, QWidget* parent)
    : QDialog(parent)
    , variants_(variants)
    , palette_(palette)
{
    setWindowTitle(tr("Variações de paleta"));
    askColor = [this](QRgb color) { return ::pickColor(color, this, tr("Cor na variação")); };

    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("variantList"));
    list_->setMinimumWidth(150);
    for (int i = 0; i < int(variants_.size()); ++i)
        list_->addItem(listText(i));
    connect(list_, &QListWidget::currentRowChanged, this, [this] {
        if (!loading_)
            showCurrent();
    });

    add_ = smallButton(tr("Nova"), "variantAdd", tr("Nova variação com as cores da paleta"), this);
    connect(add_, &QPushButton::clicked, this, [this] {
        addVariant(PaletteVariant{tr("Variação %1").arg(variants_.size() + 1), {}});
    });
    duplicate_ = smallButton(tr("Duplicar"), "variantDuplicate", tr("Cópia da variação escolhida"), this);
    connect(duplicate_, &QPushButton::clicked, this, [this] {
        if (const PaletteVariant* v = currentVariant())
            addVariant(PaletteVariant{tr("%1 (cópia)").arg(listText(list_->currentRow())), v->swaps});
    });
    remove_ = smallButton(tr("Apagar"), "variantRemove", tr("Apagar a variação escolhida"), this);
    connect(remove_, &QPushButton::clicked, this, &PaletteVariantsDialog::removeVariant);

    name_ = new QLineEdit(this);
    name_->setObjectName(QStringLiteral("variantName"));
    name_->setMaxLength(64);
    connect(name_, &QLineEdit::textChanged, this, [this](const QString& text) {
        PaletteVariant* v = currentVariant();
        if (loading_ || !v)
            return;
        v->name = text;
        if (QListWidgetItem* item = list_->currentItem())
            item->setText(listText(list_->currentRow()));
    });

    colors_ = new QTableWidget(0, 2, this);
    colors_->setObjectName(QStringLiteral("variantColors"));
    colors_->setHorizontalHeaderLabels({tr("Paleta"), tr("Na variação")});
    colors_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    colors_->verticalHeader()->setVisible(false);
    colors_->setSelectionMode(QAbstractItemView::SingleSelection);
    colors_->setItemDelegate(new SwatchDelegate(colors_));
    colors_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    colors_->setMinimumSize(260, 220);
    colors_->setToolTip(tr("Clique na coluna \"Na variação\" para escolher a cor que substitui a da paleta"));
    connect(colors_, &QTableWidget::cellClicked, this, &PaletteVariantsDialog::onCellClicked);
    connect(colors_, &QTableWidget::currentCellChanged, this, &PaletteVariantsDialog::updateButtons);

    reset_ = smallButton(tr("Restaurar"), "variantReset", tr("Volta a cor escolhida na tabela para a da paleta"),
                         this);
    connect(reset_, &QPushButton::clicked, this, &PaletteVariantsDialog::resetRow);

    hint_ = new QLabel(tr("A paleta está vazia."), this);
    hint_->setObjectName(QStringLiteral("variantHint"));
    hint_->setHidden(!palette_.isEmpty());

    auto* side = new QVBoxLayout;
    side->addWidget(list_, 1);
    auto* sideButtons = new QHBoxLayout;
    sideButtons->addWidget(add_);
    sideButtons->addWidget(duplicate_);
    sideButtons->addWidget(remove_);
    side->addLayout(sideButtons);

    auto* editor = new QVBoxLayout;
    auto* form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->addRow(tr("Nome:"), name_);
    editor->addLayout(form);
    editor->addWidget(colors_, 1);
    editor->addWidget(hint_);
    auto* resetRow = new QHBoxLayout;
    resetRow->addStretch();
    resetRow->addWidget(reset_);
    editor->addLayout(resetRow);

    auto* columns = new QHBoxLayout;
    columns->addLayout(side);
    columns->addLayout(editor, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(columns);
    addDialogButtons(this, buttons);

    loading_ = true;
    list_->setCurrentRow(variants_.empty() ? -1 : std::clamp(current, 0, int(variants_.size()) - 1));
    loading_ = false;
    showCurrent();
}

std::vector<PaletteVariant> PaletteVariantsDialog::variants() const
{
    std::vector<PaletteVariant> out;
    out.reserve(variants_.size());
    for (const PaletteVariant& v : variants_)
        out.push_back(cleanVariant(v));
    return out;
}

PaletteVariant* PaletteVariantsDialog::currentVariant()
{
    const int row = list_->currentRow();
    return row >= 0 && row < int(variants_.size()) ? &variants_[size_t(row)] : nullptr;
}

QString PaletteVariantsDialog::listText(int row) const
{
    const QString& name = variants_[size_t(row)].name;
    return name.trimmed().isEmpty() ? tr("Variação %1").arg(row + 1) : name;
}

void PaletteVariantsDialog::showCurrent()
{
    const PaletteVariant* v = currentVariant();
    loading_ = true;
    name_->setText(v ? v->name : QString());
    loading_ = false;
    name_->setEnabled(v != nullptr);
    colors_->setEnabled(v != nullptr);
    refreshColors();
}

void PaletteVariantsDialog::refreshColors()
{
    const PaletteVariant* v = currentVariant();
    const int currentRow = colors_->currentRow();
    colors_->setRowCount(int(palette_.size()));
    for (int i = 0; i < int(palette_.size()); ++i) {
        const QRgb original = palette_[i];
        const QRgb shown = v ? variantColor(*v, original) : original;
        colors_->setItem(i, 0, colorItem(original, false));
        QTableWidgetItem* target = colorItem(shown, shown != original);
        if (qAlpha(original) == 0)
            target->setFlags(Qt::NoItemFlags); // transparente nunca troca
        colors_->setItem(i, 1, target);
    }
    if (currentRow >= 0 && currentRow < colors_->rowCount())
        colors_->setCurrentCell(currentRow, 1);
    updateButtons();
}

void PaletteVariantsDialog::setSwap(QRgb from, QRgb to)
{
    PaletteVariant* v = currentVariant();
    if (!v)
        return;
    auto& swaps = v->swaps;
    swaps.erase(std::remove_if(swaps.begin(), swaps.end(), [from](const ColorSwap& s) { return s.from == from; }),
                swaps.end());
    if (to != from)
        swaps.push_back(ColorSwap{from, to});
    refreshColors();
}

void PaletteVariantsDialog::onCellClicked(int row, int column)
{
    const PaletteVariant* v = currentVariant();
    if (column != 1 || !v || row < 0 || row >= int(palette_.size()) || qAlpha(palette_[row]) == 0 || !askColor)
        return;
    const QRgb original = palette_[row];
    const std::optional<QRgb> picked = askColor(variantColor(*v, original));
    if (picked)
        setSwap(original, *picked);
}

void PaletteVariantsDialog::resetRow()
{
    const int row = colors_->currentRow();
    if (row >= 0 && row < int(palette_.size()))
        setSwap(palette_[row], palette_[row]);
}

void PaletteVariantsDialog::addVariant(PaletteVariant variant)
{
    if (int(variants_.size()) >= kMaxPaletteVariants)
        return;
    variants_.push_back(std::move(variant));
    const int row = int(variants_.size()) - 1;
    loading_ = true;
    list_->addItem(listText(row));
    list_->setCurrentRow(row);
    loading_ = false;
    showCurrent();
    name_->setFocus();
    name_->selectAll();
}

void PaletteVariantsDialog::removeVariant()
{
    const int row = list_->currentRow();
    if (row < 0 || row >= int(variants_.size()))
        return;
    variants_.erase(variants_.begin() + row);
    loading_ = true;
    delete list_->takeItem(row);
    for (int i = 0; i < list_->count(); ++i)
        list_->item(i)->setText(listText(i)); // "Variação N" sem nome acompanha a posição
    list_->setCurrentRow(std::min(row, list_->count() - 1));
    loading_ = false;
    showCurrent();
}

void PaletteVariantsDialog::updateButtons()
{
    const bool has = currentVariant() != nullptr;
    const bool room = int(variants_.size()) < kMaxPaletteVariants;
    add_->setEnabled(room);
    duplicate_->setEnabled(has && room);
    remove_->setEnabled(has);
    const int row = colors_->currentRow();
    reset_->setEnabled(has && row >= 0 && row < int(palette_.size()));
}
