#include "ToolOptionsPanel.h"

#include "Sprite.h"
#include "UiMode.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardItemModel>

#include <algorithm>
#include <cmath>

ToolOptionsPanel::ToolOptionsPanel(QWidget* parent)
    : QWidget(parent)
{
    sizeSpin_ = new QSpinBox(this);
    sizeSpin_->setObjectName(QStringLiteral("sizeSpin"));
    sizeSpin_->setRange(1, kMaxBrushSize);
    sizeSpin_->setSuffix(QStringLiteral(" px"));

    tipCombo_ = new QComboBox(this);
    tipCombo_->setObjectName(QStringLiteral("tipCombo"));
    tipCombo_->addItem(tr("Quadrada"));
    tipCombo_->addItem(tr("Redonda"));
    tipCombo_->addItem(tr("Personalizada"));
    tipCombo_->setItemData(2, tr("Um pedaço da arte como ponta: selecione e use Editar › Novo pincel da seleção (Ctrl+B)"),
                           Qt::ToolTipRole);

    brushColorCheck_ = new QCheckBox(tr("Pintar com a cor principal"), this);
    brushColorCheck_->setObjectName(QStringLiteral("brushColorCheck"));
    brushColorCheck_->setToolTip(tr("Ponta personalizada: usa só o formato dela, na cor principal"));

    inkCombo_ = new QComboBox(this);
    inkCombo_->setObjectName(QStringLiteral("inkCombo"));
    inkCombo_->addItem(tr("Normal"), int(Ink::Normal));
    inkCombo_->addItem(tr("Sombrear"), int(Ink::Shade));
    inkCombo_->addItem(tr("Pontilhado"), int(Ink::Dither));
    inkCombo_->setItemData(1, tr("O lápis troca cada pixel pela cor vizinha na paleta: clique esquerdo anda para a "
                                 "esquerda, direito para a direita"),
                           Qt::ToolTipRole);
    inkCombo_->setItemData(2, tr("O lápis só pinta as casas de um xadrez"), Qt::ToolTipRole);
    inkCombo_->setToolTip(tr("Como o Lápis pinta"));

    pixelPerfectCheck_ = new QCheckBox(tr("Pixel-perfect"), this);
    pixelPerfectCheck_->setObjectName(QStringLiteral("pixelPerfectCheck"));
    pixelPerfectCheck_->setToolTip(tr("Remove os cantos dobrados do traço (lápis de tamanho 1)"));

    filledCheck_ = new QCheckBox(tr("Formas preenchidas"), this);
    filledCheck_->setObjectName(QStringLiteral("filledCheck"));

    contiguousCheck_ = new QCheckBox(tr("Contíguo"), this);
    contiguousCheck_->setObjectName(QStringLiteral("contiguousCheck"));
    contiguousCheck_->setChecked(true);
    contiguousCheck_->setToolTip(tr("Balde e varinha mágica: só a área encostada no pixel clicado"));

    toleranceSpin_ = new QSpinBox(this);
    toleranceSpin_->setObjectName(QStringLiteral("toleranceSpin"));
    toleranceSpin_->setRange(0, 100);
    toleranceSpin_->setSuffix(QStringLiteral("%"));
    toleranceSpin_->setToolTip(tr("Balde e varinha mágica: quanto a cor pode variar e ainda contar"));

    gradientShapeCombo_ = new QComboBox(this);
    gradientShapeCombo_->setObjectName(QStringLiteral("gradientShapeCombo"));
    gradientShapeCombo_->addItem(tr("Linear"), int(GradientShape::Linear));
    gradientShapeCombo_->addItem(tr("Radial"), int(GradientShape::Radial));
    gradientShapeCombo_->setToolTip(tr("Degradê: ao longo do arrasto (linear) ou em círculo a partir do clique (radial)"));
    gradientDitherCombo_ = new QComboBox(this);
    gradientDitherCombo_->setObjectName(QStringLiteral("gradientDitherCombo"));
    gradientDitherCombo_->addItem(tr("Suave"), int(GradientDither::Smooth));
    gradientDitherCombo_->addItem(tr("2×2"), int(GradientDither::Bayer2));
    gradientDitherCombo_->addItem(tr("4×4"), int(GradientDither::Bayer4));
    gradientDitherCombo_->addItem(tr("8×8"), int(GradientDither::Bayer8));
    gradientDitherCombo_->setCurrentIndex(2);
    gradientDitherCombo_->setItemData(0, tr("Mistura as duas cores (cria cores fora da paleta)"), Qt::ToolTipRole);
    gradientDitherCombo_->setToolTip(tr("Degradê: pontilhado só com as duas cores, em padrão 2×2, 4×4 ou 8×8"));

    symmetryHCheck_ = new QCheckBox(tr("Espelhar ↔"), this);
    symmetryHCheck_->setObjectName(QStringLiteral("symmetryHCheck"));
    symmetryVCheck_ = new QCheckBox(tr("Espelhar ↕"), this);
    symmetryVCheck_->setObjectName(QStringLiteral("symmetryVCheck"));

    auto makeAxis = [this](const char* name) {
        auto* spin = new QDoubleSpinBox(this);
        spin->setObjectName(QLatin1String(name));
        spin->setDecimals(1);
        spin->setSingleStep(0.5);
        spin->setRange(0, Sprite::kMaxSize);
        return spin;
    };
    axisXSpin_ = makeAxis("axisXSpin");
    axisYSpin_ = makeAxis("axisYSpin");

    auto* form = new QFormLayout(this);
    form->setContentsMargins(6, 6, 6, 6);
    form->addRow(tr("Tamanho"), sizeSpin_);
    form->addRow(tr("Ponta"), tipCombo_);
    form->addRow(brushColorCheck_);
    form->addRow(tr("Tinta"), inkCombo_);
    form->addRow(pixelPerfectCheck_);
    form->addRow(filledCheck_);
    form->addRow(contiguousCheck_);
    form->addRow(tr("Tolerância"), toleranceSpin_);
    form->addRow(tr("Degradê"), gradientShapeCombo_);
    form->addRow(tr("Pontilhado"), gradientDitherCombo_);
    form->addRow(symmetryHCheck_);
    form->addRow(tr("Eixo X"), axisXSpin_);
    form->addRow(symmetryVCheck_);
    form->addRow(tr("Eixo Y"), axisYSpin_);

    connect(sizeSpin_, &QSpinBox::valueChanged, this, &ToolOptionsPanel::controlChanged);
    connect(tipCombo_, &QComboBox::currentIndexChanged, this, &ToolOptionsPanel::controlChanged);
    connect(inkCombo_, &QComboBox::currentIndexChanged, this, &ToolOptionsPanel::controlChanged);
    connect(gradientShapeCombo_, &QComboBox::currentIndexChanged, this, &ToolOptionsPanel::controlChanged);
    connect(gradientDitherCombo_, &QComboBox::currentIndexChanged, this, &ToolOptionsPanel::controlChanged);
    connect(toleranceSpin_, &QSpinBox::valueChanged, this, &ToolOptionsPanel::controlChanged);
    connect(axisXSpin_, &QDoubleSpinBox::valueChanged, this, &ToolOptionsPanel::controlChanged);
    connect(axisYSpin_, &QDoubleSpinBox::valueChanged, this, &ToolOptionsPanel::controlChanged);
    for (QCheckBox* c :
         {pixelPerfectCheck_, brushColorCheck_, filledCheck_, contiguousCheck_, symmetryHCheck_, symmetryVCheck_})
        connect(c, &QCheckBox::toggled, this, &ToolOptionsPanel::controlChanged);

    if (touchUi())
        enlargeForTouch(this);
    updateEnabled();
}

ToolOptions ToolOptionsPanel::options() const
{
    ToolOptions o;
    o.brush.size = sizeSpin_->value();
    const int tip = tipCombo_->currentIndex();
    o.brush.shape = tip == 2 ? BrushShape::Custom : tip == 1 ? BrushShape::Round : BrushShape::Square;
    o.brush.pixelPerfect = pixelPerfectCheck_->isChecked();
    o.brush.image = customImage_;
    o.brush.imageUsesColor = brushColorCheck_->isChecked();
    o.ink = Ink(inkCombo_->currentData().toInt());
    o.gradientShape = GradientShape(gradientShapeCombo_->currentData().toInt());
    o.gradientDither = GradientDither(gradientDitherCombo_->currentData().toInt());
    o.shapeFilled = filledCheck_->isChecked();
    o.fillContiguous = contiguousCheck_->isChecked();
    o.fillTolerance = toleranceSpin_->value();
    o.symmetry.horizontal = symmetryHCheck_->isChecked();
    o.symmetry.vertical = symmetryVCheck_->isChecked();
    // Sem tamanho de sprite, os eixos ficam no centro (-1).
    if (spriteSize_.isValid()) {
        o.symmetry.axisX2 = int(std::lround(axisXSpin_->value() * 2));
        o.symmetry.axisY2 = int(std::lround(axisYSpin_->value() * 2));
    }
    return o;
}

void ToolOptionsPanel::setOptions(const ToolOptions& o)
{
    const QSignalBlocker b1(sizeSpin_), b2(tipCombo_), b3(pixelPerfectCheck_), b4(filledCheck_),
        b5(contiguousCheck_), b6(toleranceSpin_), b7(symmetryHCheck_), b8(symmetryVCheck_), b9(axisXSpin_),
        b10(axisYSpin_), b11(inkCombo_), b12(gradientShapeCombo_), b13(gradientDitherCombo_), b14(brushColorCheck_);
    sizeSpin_->setValue(o.brush.size);
    customImage_ = o.brush.image;
    const bool custom = o.brush.shape == BrushShape::Custom && !customImage_.isNull();
    tipCombo_->setCurrentIndex(custom ? 2 : o.brush.shape == BrushShape::Round ? 1 : 0);
    pixelPerfectCheck_->setChecked(o.brush.pixelPerfect);
    brushColorCheck_->setChecked(o.brush.imageUsesColor);
    inkCombo_->setCurrentIndex(std::max(inkCombo_->findData(int(o.ink)), 0));
    gradientShapeCombo_->setCurrentIndex(std::max(gradientShapeCombo_->findData(int(o.gradientShape)), 0));
    gradientDitherCombo_->setCurrentIndex(std::max(gradientDitherCombo_->findData(int(o.gradientDither)), 0));
    filledCheck_->setChecked(o.shapeFilled);
    contiguousCheck_->setChecked(o.fillContiguous);
    toleranceSpin_->setValue(o.fillTolerance);
    symmetryHCheck_->setChecked(o.symmetry.horizontal);
    symmetryVCheck_->setChecked(o.symmetry.vertical);
    if (spriteSize_.isValid()) {
        axisXSpin_->setValue(o.symmetry.axisX2 < 0 ? spriteSize_.width() / 2.0 : o.symmetry.axisX2 / 2.0);
        axisYSpin_->setValue(o.symmetry.axisY2 < 0 ? spriteSize_.height() / 2.0 : o.symmetry.axisY2 / 2.0);
    }
    updateEnabled();
}

void ToolOptionsPanel::setSpriteSize(QSize s)
{
    if (!s.isValid())
        return;
    spriteSize_ = s;
    {
        const QSignalBlocker bx(axisXSpin_), by(axisYSpin_);
        axisXSpin_->setRange(0, s.width());
        axisYSpin_->setRange(0, s.height());
        axisXSpin_->setValue(s.width() / 2.0);
        axisYSpin_->setValue(s.height() / 2.0);
    }
    emit optionsChanged(options());
}

void ToolOptionsPanel::controlChanged()
{
    updateEnabled();
    emit optionsChanged(options());
}

void ToolOptionsPanel::updateEnabled()
{
    if (auto* model = qobject_cast<QStandardItemModel*>(tipCombo_->model()))
        model->item(2)->setEnabled(!customImage_.isNull());
    const bool custom = tipCombo_->currentIndex() == 2;
    sizeSpin_->setEnabled(!custom);
    brushColorCheck_->setEnabled(custom);
    pixelPerfectCheck_->setEnabled(sizeSpin_->value() == 1 && !custom);
    axisXSpin_->setEnabled(symmetryHCheck_->isChecked());
    axisYSpin_->setEnabled(symmetryVCheck_->isChecked());
}
