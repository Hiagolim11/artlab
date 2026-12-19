#include "NewSpriteDialog.h"

#include "DialogPresentation.h"
#include "Sprite.h"
#include "TouchColorDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <algorithm>

namespace {

const QString kWidthKey = QStringLiteral("newSprite/width");
const QString kHeightKey = QStringLiteral("newSprite/height");
constexpr int kSizeRole = Qt::UserRole + 1;

QString sizeLabel(int w, int h)
{
    return QStringLiteral("%1×%2").arg(w).arg(h);
}

} // namespace

const QList<SizePreset>& spriteSizePresets()
{
    static const QList<SizePreset> presets = [] {
        QList<SizePreset> out;
        const QString characters = NewSpriteDialog::tr("Personagens e objetos");
        for (int s : {8, 16, 24, 32, 48, 64, 96, 128, 256})
            out.append({characters, sizeLabel(s, s), QSize(s, s)});
        for (QSize s : {QSize(16, 24), QSize(16, 32), QSize(24, 32), QSize(32, 48), QSize(32, 64)})
            out.append({characters, sizeLabel(s.width(), s.height()), s});
        const QString tiles = NewSpriteDialog::tr("Tiles");
        for (int s : tileSizeChoices())
            out.append({tiles, sizeLabel(s, s), QSize(s, s)});
        const QString screens = NewSpriteDialog::tr("Telas de jogo");
        const struct
        {
            int w, h;
            const char* note;
        } screenSizes[] = {{160, 144, "Game Boy"}, {256, 224, "SNES"}, {256, 240, "NES"}, {320, 180, nullptr},
                           {320, 240, nullptr},    {384, 216, nullptr}, {480, 270, nullptr}, {640, 360, nullptr}};
        for (const auto& s : screenSizes) {
            QString label = sizeLabel(s.w, s.h);
            if (s.note)
                label += QStringLiteral(" (%1)").arg(QString::fromLatin1(s.note));
            out.append({screens, label, QSize(s.w, s.h)});
        }
        return out;
    }();
    return presets;
}

QList<int> tileSizeChoices()
{
    return {8, 16, 24, 32, 48, 64};
}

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

    const QSettings settings;
    width_->setValue(std::clamp(settings.value(kWidthKey, 32).toInt(), 1, Sprite::kMaxSize));
    height_->setValue(std::clamp(settings.value(kHeightKey, 32).toInt(), 1, Sprite::kMaxSize));

    // Tamanhos prontos por grupo; os títulos dos grupos não podem ser escolhidos.
    sizeCombo_ = new QComboBox(this);
    sizeCombo_->setObjectName(QStringLiteral("sizeCombo"));
    auto* model = new QStandardItemModel(sizeCombo_);
    QString group;
    for (const SizePreset& p : spriteSizePresets()) {
        if (p.group != group) {
            group = p.group;
            auto* header = new QStandardItem(group);
            header->setFlags(Qt::NoItemFlags);
            QFont bold = header->font();
            bold.setBold(true);
            header->setFont(bold);
            model->appendRow(header);
        }
        auto* item = new QStandardItem(p.label);
        item->setData(p.size, kSizeRole);
        model->appendRow(item);
    }
    model->appendRow(new QStandardItem(tr("Personalizado")));
    sizeCombo_->setModel(model);
    connect(sizeCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        const QSize size = sizeCombo_->itemData(index, kSizeRole).toSize();
        if (syncing_ || !size.isValid())
            return;
        syncing_ = true;
        width_->setValue(size.width());
        height_->setValue(size.height());
        syncing_ = false;
    });
    connect(width_, &QSpinBox::valueChanged, this, &NewSpriteDialog::syncCombo);
    connect(height_, &QSpinBox::valueChanged, this, &NewSpriteDialog::syncCombo);
    syncCombo();

    transparent_ = new QRadioButton(tr("Transparente"), this);
    transparent_->setObjectName(QStringLiteral("transparentBackground"));
    transparent_->setChecked(true);
    color_ = new QRadioButton(tr("Cor"), this);
    color_->setObjectName(QStringLiteral("colorBackground"));
    colorButton_ = new QPushButton(this);
    colorButton_->setObjectName(QStringLiteral("backgroundColor"));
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
    form->addRow(tr("Tamanho:"), sizeCombo_);
    form->addRow(tr("Largura:"), width_);
    form->addRow(tr("Altura:"), height_);
    form->addRow(tr("Fundo:"), background);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Criar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    addDialogButtons(this, buttons);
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

void NewSpriteDialog::accept()
{
    QSettings settings;
    settings.setValue(kWidthKey, width_->value());
    settings.setValue(kHeightKey, height_->value());
    QDialog::accept();
}

void NewSpriteDialog::syncCombo()
{
    if (syncing_)
        return;
    const QSize size(width_->value(), height_->value());
    int found = sizeCombo_->count() - 1; // "Personalizado"
    for (int i = 0; i < sizeCombo_->count(); ++i) {
        if (sizeCombo_->itemData(i, kSizeRole).toSize() == size) {
            found = i;
            break;
        }
    }
    syncing_ = true;
    sizeCombo_->setCurrentIndex(found);
    syncing_ = false;
}

void NewSpriteDialog::pickColor()
{
    const auto c = ::pickColor(background_, this, tr("Cor do fundo"));
    if (!c)
        return;
    background_ = *c;
    color_->setChecked(true);
    updateColorButton();
}

void NewSpriteDialog::updateColorButton()
{
    paintColorButton(colorButton_, background_);
}
