#include "SliceDialog.h"

#include "DialogPresentation.h"
#include "Sprite.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kPreviewSide = 256;

} // namespace

SliceDialog::SliceDialog(const QImage& image, QWidget* parent)
    : QDialog(parent)
    , image_(image)
{
    setWindowTitle(tr("Importar spritesheet"));

    auto makeSpin = [this](const char* name, int min, int max, int value) {
        auto* s = new QSpinBox(this);
        s->setObjectName(QLatin1String(name));
        s->setRange(min, max);
        s->setValue(value);
        s->setSuffix(tr(" px"));
        return s;
    };
    cellWidth_ = makeSpin("cellWidthSpin", 1, Sprite::kMaxSize, std::min(16, image.width()));
    cellHeight_ = makeSpin("cellHeightSpin", 1, Sprite::kMaxSize, std::min(16, image.height()));
    margin_ = makeSpin("marginSpin", 0, 512, 0);
    spacing_ = makeSpin("spacingSpin", 0, 512, 0);

    dropEmpty_ = new QCheckBox(tr("Ignorar células vazias no fim"), this);
    dropEmpty_->setObjectName(QStringLiteral("dropEmptyCheck"));
    dropEmpty_->setChecked(true);

    count_ = new QLabel(this);
    count_->setObjectName(QStringLiteral("countLabel"));

    preview_ = new QLabel(this);
    preview_->setObjectName(QStringLiteral("slicePreview"));
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumWidth(kPreviewSide);

    auto* form = new QFormLayout;
    form->addRow(tr("Largura da célula:"), cellWidth_);
    form->addRow(tr("Altura da célula:"), cellHeight_);
    form->addRow(tr("Margem:"), margin_);
    form->addRow(tr("Espaçamento:"), spacing_);
    form->addRow(QString(), dropEmpty_);
    form->addRow(tr("Resultado:"), count_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->setObjectName(QStringLiteral("buttons"));
    ok_ = buttons->button(QDialogButtonBox::Ok);
    ok_->setText(tr("Importar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addWidget(preview_);
    layout->addLayout(form);
    addDialogButtons(this, buttons);

    for (QSpinBox* s : {cellWidth_, cellHeight_, margin_, spacing_})
        connect(s, &QSpinBox::valueChanged, this, &SliceDialog::updateState);
    connect(dropEmpty_, &QCheckBox::toggled, this, &SliceDialog::updateState);
    updateState();
}

SliceOptions SliceDialog::options() const
{
    return {cellWidth_->value(), cellHeight_->value(), margin_->value(), spacing_->value(), dropEmpty_->isChecked()};
}

void SliceDialog::updateState()
{
    const int n = slicedFrameCount(image_, options());
    count_->setText(n == 1 ? tr("1 quadro") : tr("%1 quadros").arg(n));
    ok_->setEnabled(n > 0);
    preview_->setPixmap(renderPreview());
}

QPixmap SliceDialog::renderPreview() const
{
    if (image_.isNull())
        return {};
    // Escala inteira até caber em 256 px; imagens maiores são reduzidas para caber.
    const int side = std::max(image_.width(), image_.height());
    const double scale = side <= kPreviewSide ? double(std::max(1, kPreviewSide / side)) : double(kPreviewSide) / side;
    const QSize size(std::max(1, qRound(image_.width() * scale)), std::max(1, qRound(image_.height() * scale)));

    QImage canvas(size, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&canvas);
    // Xadrez atrás da transparência.
    const int tile = 8;
    for (int y = 0; y < size.height(); y += tile)
        for (int x = 0; x < size.width(); x += tile)
            p.fillRect(x, y, tile, tile, ((x / tile + y / tile) % 2) ? QColor(0x55, 0x55, 0x55) : QColor(0x77, 0x77, 0x77));
    p.drawImage(QRect(QPoint(0, 0), size), image_);

    // Grade: uma linha por borda de célula, em coordenadas da imagem ampliada.
    const SliceOptions o = options();
    auto fit = [&](int total, int cell) {
        const int avail = total - 2 * o.margin;
        return avail < cell ? 0 : (avail + o.spacing) / (cell + o.spacing);
    };
    const int cols = fit(image_.width(), o.cellWidth);
    const int rows = fit(image_.height(), o.cellHeight);
    if (cols > 0 && rows > 0 && cols + rows <= 4096) {
        p.setPen(QPen(QColor(255, 72, 72, 220), 1));
        const double top = o.margin * scale;
        const double bottom = (o.margin + rows * o.cellHeight + (rows - 1) * o.spacing) * scale;
        const double left = o.margin * scale;
        const double right = (o.margin + cols * o.cellWidth + (cols - 1) * o.spacing) * scale;
        for (int c = 0; c < cols; ++c) {
            const double x0 = (o.margin + c * (o.cellWidth + o.spacing)) * scale;
            const double x1 = x0 + o.cellWidth * scale - 1;
            p.drawLine(QLineF(x0, top, x0, bottom - 1));
            p.drawLine(QLineF(x1, top, x1, bottom - 1));
        }
        for (int r = 0; r < rows; ++r) {
            const double y0 = (o.margin + r * (o.cellHeight + o.spacing)) * scale;
            const double y1 = y0 + o.cellHeight * scale - 1;
            p.drawLine(QLineF(left, y0, right - 1, y0));
            p.drawLine(QLineF(left, y1, right - 1, y1));
        }
    }
    p.end();
    return QPixmap::fromImage(canvas);
}
