#include "OutlineDialog.h"

#include "DialogPresentation.h"
#include "TouchColorDialog.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QVBoxLayout>

OutlineDialog::OutlineDialog(QRgb color, QWidget* parent)
    : QDialog(parent)
    , color_(color)
{
    setWindowTitle(tr("Contorno"));

    colorButton_ = new QPushButton(this);
    colorButton_->setObjectName(QStringLiteral("outlineColor"));
    colorButton_->setAutoDefault(false);
    colorButton_->setFixedSize(40, 22);
    colorButton_->setToolTip(tr("Escolher a cor do contorno"));
    connect(colorButton_, &QPushButton::clicked, this, &OutlineDialog::pickColor);
    updateColorButton();

    side_ = new QComboBox(this);
    side_->setObjectName(QStringLiteral("outlineInside"));
    side_->addItem(tr("Por fora"));
    side_->addItem(tr("Por dentro"));
    side_->setItemData(0, tr("Pinta os pixels transparentes encostados no desenho"), Qt::ToolTipRole);
    side_->setItemData(1, tr("Pinta a borda do próprio desenho"), Qt::ToolTipRole);

    corners_ = new QCheckBox(tr("Cantos"), this);
    corners_->setObjectName(QStringLiteral("outlineCorners"));
    corners_->setToolTip(tr("A diagonal também conta: contorno quadrado em vez de arredondado"));

    auto* form = new QFormLayout;
    form->addRow(tr("Cor:"), colorButton_);
    form->addRow(tr("Lado:"), side_);
    form->addRow(corners_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    addDialogButtons(this, buttons);
}

OutlineOptions OutlineDialog::options() const
{
    OutlineOptions o;
    o.color = color_;
    o.inside = side_->currentIndex() == 1;
    o.corners = corners_->isChecked();
    return o;
}

void OutlineDialog::pickColor()
{
    const auto c = ::pickColor(color_, this, tr("Cor do contorno"));
    if (!c)
        return;
    color_ = *c;
    updateColorButton();
}

void OutlineDialog::updateColorButton()
{
    colorButton_->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid #888;")
                                    .arg(QColor::fromRgba(color_).name(QColor::HexArgb)));
}
