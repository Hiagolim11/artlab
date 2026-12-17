#include "ReplaceColorDialog.h"

#include "DialogPresentation.h"
#include "TouchColorDialog.h"

#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

ReplaceColorDialog::ReplaceColorDialog(QRgb from, QRgb to, QWidget* parent)
    : QDialog(parent)
    , from_(from)
    , to_(to)
{
    setWindowTitle(tr("Trocar cor"));

    QPushButton* fromButton =
        colorButton(QStringLiteral("replaceFrom"), tr("A cor que vai sumir"), &from_, tr("Trocar a cor"));
    QPushButton* toButton =
        colorButton(QStringLiteral("replaceTo"), tr("A cor que entra no lugar"), &to_, tr("Pela cor"));

    tolerance_ = new QSpinBox(this);
    tolerance_->setObjectName(QStringLiteral("replaceTolerance"));
    tolerance_->setRange(0, 100);
    tolerance_->setSuffix(QStringLiteral("%"));
    tolerance_->setToolTip(tr("0 troca só a cor exata; mais alto pega também as cores parecidas"));

    scope_ = new QComboBox(this);
    scope_->setObjectName(QStringLiteral("replaceScope"));
    scope_->addItem(tr("Nesta cel"), int(ReplaceScope::Cel));
    scope_->addItem(tr("Em todos os quadros da camada"), int(ReplaceScope::Layer));
    scope_->addItem(tr("Em todo o sprite"), int(ReplaceScope::Sprite));

    auto* form = new QFormLayout;
    form->addRow(tr("De:"), fromButton);
    form->addRow(tr("Para:"), toButton);
    form->addRow(tr("Tolerância:"), tolerance_);
    form->addRow(tr("Onde:"), scope_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    addDialogButtons(this, buttons);
}

ColorReplaceOptions ReplaceColorDialog::options() const
{
    ColorReplaceOptions o;
    o.from = from_;
    o.to = to_;
    o.tolerance = tolerance_->value();
    o.scope = ReplaceScope(scope_->currentData().toInt());
    return o;
}

QPushButton* ReplaceColorDialog::colorButton(const QString& objectName, const QString& tip, QRgb* color,
                                             const QString& title)
{
    auto* button = new QPushButton(this);
    button->setObjectName(objectName);
    button->setAutoDefault(false);
    button->setFixedSize(40, 22);
    button->setToolTip(tip);
    paintButton(button, *color);
    connect(button, &QPushButton::clicked, this, [this, button, color, title] {
        const auto c = ::pickColor(*color, this, title);
        if (!c)
            return;
        *color = *c;
        paintButton(button, *color);
    });
    return button;
}

void ReplaceColorDialog::paintButton(QPushButton* button, QRgb color)
{
    button->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid #888;")
                              .arg(QColor::fromRgba(color).name(QColor::HexArgb)));
}
