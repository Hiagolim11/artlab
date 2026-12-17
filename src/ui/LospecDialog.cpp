#include "LospecDialog.h"

#include "DialogPresentation.h"
#include "Lospec.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

LospecDialog::LospecDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Importar paleta do Lospec"));

    auto* label = new QLabel(tr("Nome ou link da paleta:"), this);
    field_ = new QLineEdit(this);
    field_->setObjectName(QStringLiteral("lospecSlug"));
    field_->setPlaceholderText(QStringLiteral("pico-8"));
    field_->setMinimumWidth(280);
    label->setBuddy(field_);
    auto* help = new QLabel(tr("Escolha uma paleta em lospec.com/palette-list e cole o link da página ou o nome "
                               "dela (por exemplo, pico-8 ou sweetie-16). A paleta atual do sprite é trocada."),
                            this);
    help->setWordWrap(true);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    ok_ = buttons->button(QDialogButtonBox::Ok);
    ok_->setText(tr("Importar"));
    ok_->setEnabled(false);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(field_, &QLineEdit::textChanged, this, [this] { ok_->setEnabled(!slug().isEmpty()); });

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addWidget(label);
    layout->addWidget(field_);
    layout->addWidget(help);
    addDialogButtons(this, buttons);
}

QString LospecDialog::slug() const
{
    return lospecSlug(field_->text());
}
