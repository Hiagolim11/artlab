#include "TilemapDialogs.h"

#include "DialogPresentation.h"
#include "Tilemap.h"
#include "NewSpriteDialog.h"
#include "TouchColorDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

QDialogButtonBox* okCancel(QDialog* dialog, const QString& ok)
{
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(ok);
    buttons->button(QDialogButtonBox::Cancel)->setText(QDialog::tr("Cancelar"));
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    return buttons;
}

QString sizeText(QSize s)
{
    return QStringLiteral("%1×%2").arg(s.width()).arg(s.height());
}

} // namespace

NewTilemapLayerDialog::NewTilemapLayerDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Nova camada de tilemap"));
    combo_ = new QComboBox(this);
    combo_->setObjectName(QStringLiteral("tileSizeCombo"));
    for (int s : tileSizeChoices())
        combo_->addItem(sizeText(QSize(s, s)), QSize(s, s));
    combo_->setCurrentIndex(combo_->findData(QSize(16, 16)));

    auto* hint = new QLabel(tr("O tamanho da peça vale para todas as camadas de tilemap do sprite."), this);
    hint->setWordWrap(true);

    auto* form = new QFormLayout;
    form->addRow(tr("Tamanho da peça:"), combo_);
    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    layout->addWidget(hint);
    addDialogButtons(this, okCancel(this, tr("Criar")));
}

QSize NewTilemapLayerDialog::tileSize() const
{
    return combo_->currentData().toSize();
}

void NewTilemapLayerDialog::lockTileSize(QSize size)
{
    int index = combo_->findData(size);
    if (index < 0) {
        combo_->addItem(sizeText(size), size);
        index = combo_->count() - 1;
    }
    combo_->setCurrentIndex(index);
    combo_->setEnabled(false);
}

NewTerrainDialog::NewTerrainDialog(int number, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Novo terreno"));
    name_ = new QLineEdit(tr("Terreno %1").arg(number), this);
    name_->setObjectName(QStringLiteral("terrainName"));
    colorButton_ = new QPushButton(this);
    colorButton_->setObjectName(QStringLiteral("terrainColor"));
    colorButton_->setAutoDefault(false);
    colorButton_->setFixedSize(40, 22);
    colorButton_->setToolTip(tr("Cor da guia (os cantos de terreno nas peças novas)"));
    connect(colorButton_, &QPushButton::clicked, this, &NewTerrainDialog::pickColor);
    paintColorButton(colorButton_, color_);

    auto* hint = new QLabel(tr("O ArtLab cria 15 peças já com a guia nos cantos e põe o molde 4×4 no mapa, se "
                               "houver espaço. Redesenhe as peças por cima e pinte com o Pincel de terreno."),
                            this);
    hint->setWordWrap(true);

    auto* form = new QFormLayout;
    form->addRow(tr("Nome:"), name_);
    form->addRow(tr("Cor:"), colorButton_);
    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    layout->addWidget(hint);
    addDialogButtons(this, okCancel(this, tr("Criar")));
}

QString NewTerrainDialog::name() const
{
    return name_->text().trimmed();
}

void NewTerrainDialog::pickColor()
{
    const auto c = ::pickColor(color_, this, tr("Cor do terreno"));
    if (!c)
        return;
    color_ = *c | 0xff000000; // a guia é opaca
    paintColorButton(colorButton_, color_);
}

TileAnimationDialog::TileAnimationDialog(int current, const QString& title, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(title);
    spin_ = new QSpinBox(this);
    spin_->setObjectName(QStringLiteral("tileFramesSpin"));
    spin_->setRange(2, kMaxTileFrames);
    spin_->setValue(current > 1 ? current : 4);

    auto* hint = new QLabel(tr("No quadro f da linha do tempo a peça mostra o quadro f mod N: pinte cada quadro da "
                               "peça no mapa, no quadro da linha do tempo correspondente. Para tudo recomeçar junto, "
                               "use na linha do tempo um múltiplo das contagens das peças."),
                            this);
    hint->setWordWrap(true);

    auto* form = new QFormLayout;
    form->addRow(tr("Quadros:"), spin_);
    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    layout->addWidget(hint);
    addDialogButtons(this, okCancel(this, tr("Animar")));
}

int TileAnimationDialog::frameCount() const
{
    return spin_->value();
}
