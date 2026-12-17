#include "SpriteSizeDialog.h"

#include "DialogPresentation.h"
#include "Sprite.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

int side(double value)
{
    return std::clamp(int(std::lround(value)), 1, Sprite::kMaxSize);
}

constexpr int kMaxPercent = 1000;

} // namespace

SpriteSizeDialog::SpriteSizeDialog(QSize current, QWidget* parent)
    : QDialog(parent)
    , current_(current)
{
    setWindowTitle(tr("Redimensionar sprite"));

    auto makeSpin = [this](const QString& name, int value) {
        auto* s = new QSpinBox(this);
        s->setObjectName(name);
        s->setRange(1, Sprite::kMaxSize);
        s->setValue(value);
        s->setSuffix(tr(" px"));
        return s;
    };
    width_ = makeSpin(QStringLiteral("widthSpin"), current.width());
    height_ = makeSpin(QStringLiteral("heightSpin"), current.height());
    percent_ = new QSpinBox(this);
    percent_->setObjectName(QStringLiteral("percentSpin"));
    percent_->setRange(1, kMaxPercent);
    percent_->setValue(100);
    percent_->setSuffix(tr(" %"));
    keepRatio_ = new QCheckBox(tr("Manter proporção"), this);
    keepRatio_->setObjectName(QStringLiteral("keepRatio"));
    keepRatio_->setChecked(true);

    connect(width_, &QSpinBox::valueChanged, this, &SpriteSizeDialog::onWidth);
    connect(height_, &QSpinBox::valueChanged, this, &SpriteSizeDialog::onHeight);
    connect(percent_, &QSpinBox::valueChanged, this, &SpriteSizeDialog::onPercent);

    auto* form = new QFormLayout;
    form->addRow(tr("Atual:"), new QLabel(tr("%1×%2 px").arg(current.width()).arg(current.height()), this));
    form->addRow(tr("Escala:"), percent_);
    form->addRow(tr("Largura:"), width_);
    form->addRow(tr("Altura:"), height_);
    form->addRow(QString(), keepRatio_);

    auto* note = new QLabel(tr("Pixels nítidos: cada pixel vira um bloco (ou blocos viram um pixel)."), this);
    note->setWordWrap(true);
    note->setEnabled(false);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    layout->addWidget(note);
    addDialogButtons(this, buttons);
}

QSize SpriteSizeDialog::size() const
{
    return QSize(width_->value(), height_->value());
}

void SpriteSizeDialog::onWidth(int w)
{
    const int h = keepRatio_->isChecked() ? side(double(w) * current_.height() / current_.width()) : height_->value();
    setSizes(QSize(w, h), int(std::lround(100.0 * w / current_.width())));
}

void SpriteSizeDialog::onHeight(int h)
{
    const int w = keepRatio_->isChecked() ? side(double(h) * current_.width() / current_.height()) : width_->value();
    setSizes(QSize(w, h), int(std::lround(100.0 * h / current_.height())));
}

void SpriteSizeDialog::onPercent(int percent)
{
    // Os dois lados na mesma escala, limitada para nenhum passar do máximo.
    const double limit = std::min(double(Sprite::kMaxSize) / current_.width(), double(Sprite::kMaxSize) / current_.height());
    const double scale = std::min(percent / 100.0, limit);
    setSizes(QSize(side(current_.width() * scale), side(current_.height() * scale)), percent);
}

void SpriteSizeDialog::setSizes(QSize size, int percent)
{
    const QSignalBlocker bw(width_), bh(height_), bp(percent_);
    width_->setValue(size.width());
    height_->setValue(size.height());
    percent_->setValue(std::clamp(percent, 1, kMaxPercent));
}
