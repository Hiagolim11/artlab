#include "CanvasSizeDialog.h"

#include "DialogPresentation.h"
#include "Sprite.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

CanvasSizeDialog::CanvasSizeDialog(QSize current, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Tamanho da tela"));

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

    auto* currentLabel = new QLabel(tr("%1×%2 px").arg(current.width()).arg(current.height()), this);
    currentLabel->setObjectName(QStringLiteral("currentSizeLabel"));

    // Setas apontam para onde a arte vai; o ponto é o centro.
    static const char* const kArrows[9] = {"↖", "↑", "↗", "←", "•", "→", "↙", "↓", "↘"};
    static const char* const kTips[9] = {
        QT_TR_NOOP("Canto de cima, à esquerda"), QT_TR_NOOP("Em cima, no meio"), QT_TR_NOOP("Canto de cima, à direita"),
        QT_TR_NOOP("À esquerda, no meio"),       QT_TR_NOOP("Centro"),           QT_TR_NOOP("À direita, no meio"),
        QT_TR_NOOP("Canto de baixo, à esquerda"), QT_TR_NOOP("Embaixo, no meio"), QT_TR_NOOP("Canto de baixo, à direita"),
    };
    anchors_ = new QButtonGroup(this);
    anchors_->setExclusive(true);
    auto* grid = new QGridLayout;
    grid->setSpacing(2);
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const int id = row * 3 + column;
            auto* b = new QToolButton(this);
            b->setObjectName(QStringLiteral("anchor-%1-%2").arg(column).arg(row));
            b->setText(QString::fromUtf8(kArrows[id]));
            b->setToolTip(tr(kTips[id]));
            b->setCheckable(true);
            b->setFixedSize(28, 28);
            anchors_->addButton(b, id);
            grid->addWidget(b, row, column);
        }
    }
    anchors_->button(4)->setChecked(true);
    auto* anchorRow = new QHBoxLayout;
    anchorRow->addLayout(grid);
    anchorRow->addStretch();

    auto* form = new QFormLayout;
    form->addRow(tr("Atual:"), currentLabel);
    form->addRow(tr("Largura:"), width_);
    form->addRow(tr("Altura:"), height_);
    form->addRow(tr("Âncora:"), anchorRow);

    auto* note = new QLabel(tr("Aumentar abre espaço transparente; diminuir corta o que sair da tela."), this);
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

QSize CanvasSizeDialog::size() const
{
    return QSize(width_->value(), height_->value());
}

CanvasAnchor CanvasSizeDialog::anchor() const
{
    const int id = anchors_->checkedId();
    return id < 0 ? CanvasAnchor{} : CanvasAnchor{id % 3, id / 3};
}
