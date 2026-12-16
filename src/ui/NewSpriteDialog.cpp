#include "NewSpriteDialog.h"

#include "Sprite.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

NewSpriteDialog::NewSpriteDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Novo sprite"));

    auto makeSpin = [this](const QString& name) {
        auto* s = new QSpinBox(this);
        s->setObjectName(name);
        s->setRange(1, Sprite::kMaxSize);
        s->setValue(32);
        s->setSuffix(tr(" px"));
        return s;
    };
    width_ = makeSpin(QStringLiteral("widthSpin"));
    height_ = makeSpin(QStringLiteral("heightSpin"));

    auto* presets = new QHBoxLayout;
    for (int size : {16, 32, 48, 64, 128, 256}) {
        auto* b = new QPushButton(QString::number(size), this);
        b->setToolTip(tr("%1×%1 px").arg(size));
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, [this, size] { setPreset(size); });
        presets->addWidget(b);
    }

    transparent_ = new QRadioButton(tr("Transparente"), this);
    transparent_->setObjectName(QStringLiteral("transparentBackground"));
    transparent_->setChecked(true);
    color_ = new QRadioButton(tr("Cor"), this);
    color_->setObjectName(QStringLiteral("colorBackground"));
    colorButton_ = new QPushButton(this);
    colorButton_->setAutoDefault(false);
    colorButton_->setFixedSize(40, 22);
    colorButton_->setToolTip(tr("Escolher a cor do fundo"));
    connect(colorButton_, &QPushButton::clicked, this, &NewSpriteDialog::pickColor);
    updateColorButton();

    auto* background = new QHBoxLayout;
    background->addWidget(transparent_);
    background->addWidget(color_);
    background->addWidget(colorButton_);
    background->addStretch();

    auto* form = new QFormLayout;
    form->addRow(tr("Largura:"), width_);
    form->addRow(tr("Altura:"), height_);
    form->addRow(tr("Tamanhos:"), presets);
    form->addRow(tr("Fundo:"), background);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Criar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(buttons);
}

NewSpriteOptions NewSpriteDialog::options() const
{
    NewSpriteOptions o;
    o.width = width_->value();
    o.height = height_->value();
    if (color_->isChecked())
        o.background = background_;
    return o;
}

void NewSpriteDialog::setPreset(int size)
{
    width_->setValue(size);
    height_->setValue(size);
}

void NewSpriteDialog::pickColor()
{
    const QColor c = QColorDialog::getColor(QColor::fromRgba(background_), this, tr("Cor do fundo"),
                                            QColorDialog::ShowAlphaChannel);
    if (!c.isValid())
        return;
    background_ = c.rgba();
    color_->setChecked(true);
    updateColorButton();
}

void NewSpriteDialog::updateColorButton()
{
    colorButton_->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid #888;")
                                    .arg(QColor::fromRgba(background_).name(QColor::HexArgb)));
}
