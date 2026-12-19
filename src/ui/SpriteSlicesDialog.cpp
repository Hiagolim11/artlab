#include "SpriteSlicesDialog.h"

#include "DialogPresentation.h"
#include "TouchColorDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QHBoxLayout* row(std::initializer_list<QWidget*> widgets)
{
    auto* layout = new QHBoxLayout;
    layout->setContentsMargins(0, 0, 0, 0);
    for (QWidget* w : widgets)
        layout->addWidget(w);
    return layout;
}

void enable(std::initializer_list<QSpinBox*> spins, bool on)
{
    for (QSpinBox* s : spins)
        s->setEnabled(on);
}

} // namespace

SpriteSlicesDialog::SpriteSlicesDialog(const std::vector<SpriteSlice>& slices, QSize spriteSize, int current,
                                       QWidget* parent)
    : QDialog(parent)
    , slices_(slices)
    , size_(spriteSize)
{
    setWindowTitle(tr("Slices"));

    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("sliceList"));
    list_->setMinimumWidth(140);
    for (const SpriteSlice& s : slices_)
        list_->addItem(s.name);
    connect(list_, &QListWidget::currentRowChanged, this, [this] {
        if (!loading_)
            showCurrent();
    });

    auto* add = new QPushButton(tr("Nova"), this);
    add->setObjectName(QStringLiteral("sliceAdd"));
    add->setAutoDefault(false);
    add->setToolTip(tr("Nova slice do tamanho do sprite"));
    connect(add, &QPushButton::clicked, this, &SpriteSlicesDialog::addSlice);
    remove_ = new QPushButton(tr("Apagar"), this);
    remove_->setObjectName(QStringLiteral("sliceRemove"));
    remove_->setAutoDefault(false);
    connect(remove_, &QPushButton::clicked, this, &SpriteSlicesDialog::removeSlice);

    editor_ = new QWidget(this);
    name_ = new QLineEdit(editor_);
    name_->setObjectName(QStringLiteral("sliceName"));
    name_->setMaxLength(64);
    connect(name_, &QLineEdit::textChanged, this, &SpriteSlicesDialog::storeCurrent);

    color_ = new QPushButton(editor_);
    color_->setObjectName(QStringLiteral("sliceColor"));
    color_->setAutoDefault(false);
    color_->setFixedSize(40, 22);
    color_->setToolTip(tr("Escolher a cor da slice"));
    connect(color_, &QPushButton::clicked, this, &SpriteSlicesDialog::pickColor);

    const int w = size_.width();
    const int h = size_.height();
    const auto spin = [this](const char* name, const QString& prefix, const QString& tip, int min, int max) {
        auto* s = new QSpinBox(editor_);
        s->setObjectName(QLatin1String(name));
        s->setRange(min, max);
        s->setPrefix(prefix);
        s->setToolTip(tip);
        connect(s, &QSpinBox::valueChanged, this, &SpriteSlicesDialog::storeCurrent);
        return s;
    };
    x_ = spin("sliceX", tr("X "), tr("Coluna do canto esquerdo"), 0, w - 1);
    y_ = spin("sliceY", tr("Y "), tr("Linha do topo"), 0, h - 1);
    w_ = spin("sliceW", tr("L "), tr("Largura"), 1, w);
    h_ = spin("sliceH", tr("A "), tr("Altura"), 1, h);

    nine_ = new QCheckBox(tr("9-slice (centro)"), editor_);
    nine_->setObjectName(QStringLiteral("sliceNine"));
    nine_->setToolTip(tr("O que fica fora do centro são as bordas que não esticam"));
    connect(nine_, &QCheckBox::toggled, this, &SpriteSlicesDialog::setNine);
    const QString fromCorner = tr(", a partir do canto da slice");
    centerX_ = spin("centerX", tr("X "), tr("Coluna do centro") + fromCorner, 0, w - 1);
    centerY_ = spin("centerY", tr("Y "), tr("Linha do centro") + fromCorner, 0, h - 1);
    centerW_ = spin("centerW", tr("L "), tr("Largura do centro"), 1, w);
    centerH_ = spin("centerH", tr("A "), tr("Altura do centro"), 1, h);

    pivot_ = new QCheckBox(tr("Pivô"), editor_);
    pivot_->setObjectName(QStringLiteral("slicePivot"));
    pivot_->setToolTip(tr("Ponto de origem para a engine (por exemplo, os pés do personagem)"));
    connect(pivot_, &QCheckBox::toggled, this, &SpriteSlicesDialog::setPivot);
    pivotX_ = spin("pivotX", tr("X "), tr("Coluna do pivô") + fromCorner, 0, w);
    pivotY_ = spin("pivotY", tr("Y "), tr("Linha do pivô") + fromCorner, 0, h);
    preset_ = new QComboBox(editor_);
    preset_->setObjectName(QStringLiteral("pivotPreset"));
    preset_->addItems({tr("Posição rápida…"), tr("Centro"), tr("Base ao centro"), tr("Canto superior esquerdo")});
    connect(preset_, &QComboBox::currentIndexChanged, this, &SpriteSlicesDialog::applyPreset);

    auto* form = new QFormLayout(editor_);
    form->setContentsMargins(0, 0, 0, 0);
    form->addRow(tr("Nome:"), name_);
    form->addRow(tr("Cor:"), color_);
    form->addRow(tr("Posição:"), row({x_, y_}));
    form->addRow(tr("Tamanho:"), row({w_, h_}));
    form->addRow(nine_, row({centerX_, centerY_, centerW_, centerH_}));
    form->addRow(pivot_, row({pivotX_, pivotY_, preset_}));

    auto* side = new QVBoxLayout;
    side->addWidget(list_);
    side->addLayout(row({add, remove_}));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* columns = new QHBoxLayout;
    columns->addLayout(side);
    columns->addWidget(editor_, 1);
    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(columns);
    addDialogButtons(this, buttons);

    loading_ = true;
    list_->setCurrentRow(slices_.empty() ? -1 : std::clamp(current, 0, int(slices_.size()) - 1));
    loading_ = false;
    showCurrent();
}

std::vector<SpriteSlice> SpriteSlicesDialog::slices() const
{
    std::vector<SpriteSlice> out;
    for (const SpriteSlice& s : slices_)
        if (std::optional<SpriteSlice> clean = clampSlice(s, size_))
            out.push_back(std::move(*clean));
    return out;
}

SpriteSlice* SpriteSlicesDialog::currentSlice()
{
    const int row = list_->currentRow();
    return row >= 0 && row < int(slices_.size()) ? &slices_[size_t(row)] : nullptr;
}

void SpriteSlicesDialog::showCurrent()
{
    const SpriteSlice* s = currentSlice();
    editor_->setEnabled(s != nullptr);
    remove_->setEnabled(s != nullptr);
    if (!s)
        return;
    loading_ = true;
    name_->setText(s->name);
    paintColorButton(color_, s->color | 0xff000000);
    x_->setValue(s->bounds.x());
    y_->setValue(s->bounds.y());
    w_->setValue(s->bounds.width());
    h_->setValue(s->bounds.height());
    const QRect center = s->center.value_or(QRect(0, 0, 1, 1));
    nine_->setChecked(s->center.has_value());
    centerX_->setValue(center.x());
    centerY_->setValue(center.y());
    centerW_->setValue(center.width());
    centerH_->setValue(center.height());
    const QPoint pivot = s->pivot.value_or(QPoint());
    pivot_->setChecked(s->pivot.has_value());
    pivotX_->setValue(pivot.x());
    pivotY_->setValue(pivot.y());
    enable({centerX_, centerY_, centerW_, centerH_}, s->center.has_value());
    enable({pivotX_, pivotY_}, s->pivot.has_value());
    loading_ = false;
}

void SpriteSlicesDialog::storeCurrent()
{
    if (loading_)
        return;
    SpriteSlice* s = currentSlice();
    if (!s)
        return;
    s->name = name_->text();
    s->bounds = QRect(x_->value(), y_->value(), w_->value(), h_->value());
    if (nine_->isChecked())
        s->center = QRect(centerX_->value(), centerY_->value(), centerW_->value(), centerH_->value());
    else
        s->center.reset();
    if (pivot_->isChecked())
        s->pivot = QPoint(pivotX_->value(), pivotY_->value());
    else
        s->pivot.reset();
    if (QListWidgetItem* item = list_->currentItem())
        item->setText(s->name);
}

void SpriteSlicesDialog::setNine(bool on)
{
    if (loading_)
        return;
    const SpriteSlice* s = currentSlice();
    if (!s)
        return;
    if (on) {
        // Terços da slice: as bordas ficam com um terço de cada lado.
        const int w = s->bounds.width();
        const int h = s->bounds.height();
        loading_ = true;
        centerX_->setValue(w / 3);
        centerY_->setValue(h / 3);
        centerW_->setValue(std::max(1, w - 2 * (w / 3)));
        centerH_->setValue(std::max(1, h - 2 * (h / 3)));
        loading_ = false;
    }
    enable({centerX_, centerY_, centerW_, centerH_}, on);
    storeCurrent();
}

void SpriteSlicesDialog::setPivot(bool on)
{
    if (loading_)
        return;
    const SpriteSlice* s = currentSlice();
    if (!s)
        return;
    if (on) {
        loading_ = true;
        pivotX_->setValue(s->bounds.width() / 2); // base ao centro
        pivotY_->setValue(s->bounds.height());
        loading_ = false;
    }
    enable({pivotX_, pivotY_}, on);
    storeCurrent();
}

void SpriteSlicesDialog::applyPreset(int index)
{
    if (loading_ || index <= 0)
        return;
    const SpriteSlice* s = currentSlice();
    if (!s)
        return;
    const int w = s->bounds.width();
    const int h = s->bounds.height();
    const QPoint p = index == 1 ? QPoint(w / 2, h / 2) : index == 2 ? QPoint(w / 2, h) : QPoint(0, 0);
    loading_ = true;
    pivot_->setChecked(true);
    pivotX_->setValue(p.x());
    pivotY_->setValue(p.y());
    enable({pivotX_, pivotY_}, true);
    preset_->setCurrentIndex(0);
    loading_ = false;
    storeCurrent();
}

void SpriteSlicesDialog::addSlice()
{
    if (int(slices_.size()) >= kMaxSlices)
        return;
    const int n = int(slices_.size());
    SpriteSlice s;
    s.name = tr("Slice %1").arg(n + 1);
    s.color = defaultSliceColor(n);
    s.bounds = QRect(QPoint(0, 0), size_);
    slices_.push_back(s);
    loading_ = true;
    list_->addItem(s.name);
    list_->setCurrentRow(n);
    loading_ = false;
    showCurrent();
    name_->setFocus();
    name_->selectAll();
}

void SpriteSlicesDialog::removeSlice()
{
    const int row = list_->currentRow();
    if (row < 0 || row >= int(slices_.size()))
        return;
    slices_.erase(slices_.begin() + row);
    loading_ = true;
    delete list_->takeItem(row);
    list_->setCurrentRow(std::min(row, list_->count() - 1));
    loading_ = false;
    showCurrent();
}

void SpriteSlicesDialog::pickColor()
{
    SpriteSlice* s = currentSlice();
    if (!s)
        return;
    const auto c = ::pickColor(s->color, this, tr("Cor da slice"));
    if (!c)
        return;
    s->color = qRgb(qRed(*c), qGreen(*c), qBlue(*c));
    paintColorButton(color_, s->color);
}
