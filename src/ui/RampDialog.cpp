#include "RampDialog.h"

#include "DialogPresentation.h"
#include "TouchColorDialog.h"

#include <QColor>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

// Faixa com um quadrado por cor, da mais escura (esquerda) à mais clara.
class RampPreview : public QWidget
{
public:
    explicit RampPreview(const QList<QRgb>* colors, QWidget* parent)
        : QWidget(parent)
        , colors_(colors)
    {
        setMinimumSize(240, 32);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const int n = int(colors_->size());
        if (n == 0)
            return;
        const QRect r = rect().adjusted(0, 0, -1, -1);
        for (int i = 0; i < n; ++i) {
            const int x0 = r.left() + r.width() * i / n;
            const int x1 = r.left() + r.width() * (i + 1) / n;
            p.fillRect(QRect(x0, r.top(), x1 - x0, r.height()), QColor::fromRgb(colors_->at(i)));
        }
        p.setPen(QColor(0x88, 0x88, 0x88));
        p.drawRect(r);
    }

private:
    const QList<QRgb>* colors_;
};

} // namespace

RampDialog::RampDialog(const RampOptions& initial, QWidget* parent)
    : QDialog(parent)
    , base_(initial.base)
{
    setWindowTitle(tr("Gerar rampa de cores"));

    baseButton_ = new QPushButton(this);
    baseButton_->setObjectName(QStringLiteral("rampBase"));
    baseButton_->setAutoDefault(false);
    baseButton_->setFixedSize(40, 22);
    baseButton_->setToolTip(tr("A cor do meio da rampa"));
    paintBase();
    connect(baseButton_, &QPushButton::clicked, this, [this] {
        const auto c = ::pickColor(base_, this, tr("Cor base da rampa"));
        if (!c)
            return;
        base_ = *c;
        paintBase();
        updatePreview();
    });

    count_ = spin("rampCount", 2, 16, initial.count, QString(), tr("Quantas cores a rampa tem"));
    hue_ = spin("rampHue", 0, 90, initial.hueShift, QStringLiteral("°"),
                tr("Quanto o matiz gira nas pontas: sombras para o azul, luzes para o amarelo"));
    saturation_ = spin("rampSaturation", 0, 50, initial.saturationLoss, QStringLiteral("%"),
                       tr("Quanto a saturação cai nas cores mais escuras e mais claras"));
    lightness_ = spin("rampLightness", 20, 95, initial.lightnessRange, QStringLiteral("%"),
                      tr("A distância de claridade entre a cor mais escura e a mais clara"));

    previewBox_ = new RampPreview(&preview_, this);
    previewBox_->setObjectName(QStringLiteral("rampPreview"));

    auto* form = new QFormLayout;
    form->addRow(tr("Cor base:"), baseButton_);
    form->addRow(tr("Cores:"), count_);
    form->addRow(tr("Giro do matiz:"), hue_);
    form->addRow(tr("Perda de saturação:"), saturation_);
    form->addRow(tr("Faixa de claridade:"), lightness_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Adicionar"));
    buttons->button(QDialogButtonBox::Ok)->setToolTip(tr("Adiciona à paleta as cores que ainda não estão nela"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    layout->addWidget(previewBox_);
    addDialogButtons(this, buttons);

    updatePreview();
}

RampOptions RampDialog::options() const
{
    RampOptions o;
    o.base = base_;
    o.count = count_->value();
    o.hueShift = hue_->value();
    o.saturationLoss = saturation_->value();
    o.lightnessRange = lightness_->value();
    return o;
}

QSpinBox* RampDialog::spin(const char* objectName, int min, int max, int value, const QString& suffix,
                           const QString& tip)
{
    auto* s = new QSpinBox(this);
    s->setObjectName(QLatin1String(objectName));
    s->setRange(min, max);
    s->setValue(value);
    s->setSuffix(suffix);
    s->setToolTip(tip);
    connect(s, &QSpinBox::valueChanged, this, &RampDialog::updatePreview);
    return s;
}

void RampDialog::paintBase()
{
    paintColorButton(baseButton_, base_);
}

void RampDialog::updatePreview()
{
    if (!count_ || !hue_ || !saturation_ || !lightness_ || !previewBox_)
        return; // ainda montando o diálogo
    preview_ = colorRamp(options());
    previewBox_->update();
}
