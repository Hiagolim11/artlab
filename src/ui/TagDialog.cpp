#include "TagDialog.h"

#include "DialogPresentation.h"
#include "TouchColorDialog.h"

#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

TagDialog::TagDialog(const FrameTag& initial, bool editing, QWidget* parent)
    : QDialog(parent)
    , tag_(initial)
{
    setWindowTitle(editing ? tr("Editar tag") : tr("Nova tag"));

    name_ = new QLineEdit(initial.name, this);
    name_->setObjectName(QStringLiteral("tagName"));
    name_->setMaxLength(64);
    name_->selectAll();

    color_ = new QPushButton(this);
    color_->setObjectName(QStringLiteral("tagColor"));
    color_->setAutoDefault(false);
    color_->setFixedSize(40, 22);
    color_->setToolTip(tr("Escolher a cor da tag"));
    connect(color_, &QPushButton::clicked, this, &TagDialog::pickColor);
    updateColorButton();

    direction_ = new QComboBox(this);
    direction_->setObjectName(QStringLiteral("tagDirection"));
    direction_->addItem(tr("Para frente"), int(TagDirection::Forward));
    direction_->addItem(tr("Ao contrário"), int(TagDirection::Reverse));
    direction_->addItem(tr("Vai e volta"), int(TagDirection::PingPong));
    direction_->setCurrentIndex(direction_->findData(int(initial.direction)));

    auto* frames = new QLabel(initial.from == initial.to
                                  ? tr("Quadro %1").arg(initial.from + 1)
                                  : tr("Quadros %1 a %2").arg(initial.from + 1).arg(initial.to + 1),
                              this);
    frames->setObjectName(QStringLiteral("tagFrames"));

    auto* form = new QFormLayout;
    form->addRow(tr("Nome:"), name_);
    form->addRow(tr("Cor:"), color_);
    form->addRow(tr("Sentido:"), direction_);
    form->addRow(tr("Quadros:"), frames);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    if (editing) {
        auto* remove = buttons->addButton(tr("Apagar tag"), QDialogButtonBox::DestructiveRole);
        remove->setObjectName(QStringLiteral("removeTag"));
        remove->setAutoDefault(false);
        connect(remove, &QPushButton::clicked, this, [this] {
            remove_ = true;
            accept();
        });
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    addDialogButtons(this, buttons);
}

TagDialogResult TagDialog::result() const
{
    TagDialogResult r;
    r.tag = tag_;
    r.tag.name = name_->text().trimmed();
    r.tag.direction = TagDirection(direction_->currentData().toInt());
    r.remove = remove_;
    return r;
}

void TagDialog::pickColor()
{
    const auto c = ::pickColor(tag_.color, this, tr("Cor da tag"));
    if (!c)
        return;
    tag_.color = qRgb(qRed(*c), qGreen(*c), qBlue(*c));
    updateColorButton();
}

void TagDialog::updateColorButton()
{
    color_->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid #888;")
                              .arg(QColor::fromRgb(tag_.color).name()));
}
