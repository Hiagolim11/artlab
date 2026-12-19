#include "RotateDialog.h"

#include "DialogPresentation.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

namespace {

// Desenha a imagem girada centralizada, num zoom inteiro quando cabe, sobre um xadrez.
class RotatePreview : public QWidget
{
public:
    explicit RotatePreview(std::function<QImage()> image, QWidget* parent)
        : QWidget(parent)
        , image_(std::move(image))
    {
        setMinimumSize(220, 220);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const int cell = 8;
        for (int y = 0; y < height(); y += cell)
            for (int x = 0; x < width(); x += cell)
                p.fillRect(x, y, cell, cell, ((x + y) / cell) % 2 ? QColor(0x5a, 0x55, 0x60) : QColor(0x44, 0x40, 0x48));
        const QImage img = image_();
        if (img.isNull() || img.width() == 0 || img.height() == 0)
            return;
        const double fit = std::min(double(width() - 8) / img.width(), double(height() - 8) / img.height());
        const double zoom = fit >= 1 ? std::floor(fit) : fit;
        const QSizeF size(img.width() * zoom, img.height() * zoom);
        const QRectF target(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawImage(target, img);
    }

private:
    std::function<QImage()> image_;
};

} // namespace

RotateDialog::RotateDialog(const QImage& content, const RotateOptions& initial, QWidget* parent)
    : QDialog(parent)
    , content_(content)
{
    setWindowTitle(tr("Girar"));

    angle_ = new QSpinBox(this);
    angle_->setObjectName(QStringLiteral("rotateAngle"));
    angle_->setRange(-180, 180);
    angle_->setSuffix(QStringLiteral("°"));
    angle_->setValue(std::clamp(initial.degrees, -180, 180));
    angle_->setToolTip(tr("Positivo gira no sentido horário"));
    slider_ = new QSlider(Qt::Horizontal, this);
    slider_->setObjectName(QStringLiteral("rotateSlider"));
    slider_->setRange(-180, 180);
    slider_->setPageStep(15);
    slider_->setValue(angle_->value());
    connect(angle_, &QSpinBox::valueChanged, slider_, &QSlider::setValue);
    connect(slider_, &QSlider::valueChanged, angle_, &QSpinBox::setValue);
    connect(angle_, &QSpinBox::valueChanged, this, &RotateDialog::schedulePreview);

    method_ = new QComboBox(this);
    method_->setObjectName(QStringLiteral("rotateMethod"));
    method_->addItem(tr("RotSprite (suave)"), int(RotateMethod::RotSprite));
    method_->addItem(tr("Pixel a pixel"), int(RotateMethod::Nearest));
    method_->setCurrentIndex(method_->findData(int(initial.method)));
    method_->setToolTip(tr("RotSprite mantém as linhas limpas; Pixel a pixel é o giro simples"));
    connect(method_, &QComboBox::currentIndexChanged, this, &RotateDialog::schedulePreview);

    preview_ = new RotatePreview([this] { return previewImage(); }, this);
    preview_->setObjectName(QStringLiteral("rotatePreview"));

    timer_ = new QTimer(this);
    timer_->setSingleShot(true);
    timer_->setInterval(60);
    connect(timer_, &QTimer::timeout, preview_, qOverload<>(&QWidget::update));

    auto* angleRow = new QHBoxLayout;
    angleRow->addWidget(angle_);
    angleRow->addWidget(slider_, 1);
    auto* form = new QFormLayout;
    form->addRow(tr("Ângulo:"), angleRow);
    form->addRow(tr("Método:"), method_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Girar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    layout->addWidget(preview_, 1);
    addDialogButtons(this, buttons);
}

RotateOptions RotateDialog::options() const
{
    RotateOptions o;
    o.degrees = angle_->value();
    o.method = RotateMethod(method_->currentData().toInt());
    return o;
}

QImage RotateDialog::previewImage() const
{
    if (stale_)
        refreshPreview();
    return rotated_;
}

void RotateDialog::schedulePreview()
{
    stale_ = true;
    timer_->start();
}

void RotateDialog::refreshPreview() const
{
    const RotateOptions o = options();
    rotated_ = rotatedImage(content_, o.degrees, o.method);
    stale_ = false;
}
