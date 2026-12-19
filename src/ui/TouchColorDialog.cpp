#include "TouchColorDialog.h"

#include "DialogPresentation.h"
#include "TouchLayout.h"
#include "UiMode.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {

// Xadrez atrás das cores com transparência.
void paintChecker(QPainter& p, const QRect& r)
{
    constexpr int kSquare = 8;
    p.save();
    p.setClipRect(r);
    p.fillRect(r, QColor(0x46, 0x42, 0x4c));
    for (int y = r.top(); y <= r.bottom(); y += kSquare)
        for (int x = r.left() + ((y - r.top()) / kSquare % 2) * kSquare; x <= r.right(); x += 2 * kSquare)
            p.fillRect(QRect(x, y, kSquare, kSquare), QColor(0x3c, 0x38, 0x42));
    p.restore();
}

// Posição (0..size-1) → valor (0..max), com os extremos exatos nas bordas.
int valueAt(int pos, int size, int max)
{
    if (size <= 1)
        return 0;
    return int(std::lround(std::clamp(pos, 0, size - 1) * double(max) / (size - 1)));
}

int posOf(int value, int size, int max)
{
    return max <= 0 ? 0 : int(std::lround(value * double(size - 1) / max));
}

std::optional<QRgb> parseHex(QString text)
{
    text = text.trimmed();
    if (text.startsWith(QLatin1Char('#')))
        text.remove(0, 1);
    if (text.size() != 6 && text.size() != 8)
        return std::nullopt;
    bool ok = false;
    const uint v = text.toUInt(&ok, 16);
    if (!ok)
        return std::nullopt;
    if (text.size() == 6)
        return qRgba((v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff, 255);
    return qRgba(v >> 24, (v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff);
}

QString formatHex(QRgb c)
{
    QString s = QStringLiteral("#%1%2%3")
                    .arg(qRed(c), 2, 16, QLatin1Char('0'))
                    .arg(qGreen(c), 2, 16, QLatin1Char('0'))
                    .arg(qBlue(c), 2, 16, QLatin1Char('0'));
    if (qAlpha(c) < 255)
        s += QStringLiteral("%1").arg(qAlpha(c), 2, 16, QLatin1Char('0'));
    return s;
}

} // namespace

// Quadrado de saturação (→) e brilho (↑) para a matiz atual.
class TouchSvSquare : public QWidget
{
public:
    explicit TouchSvSquare(QWidget* parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("sv-square"));
        setMinimumSize(160, 160);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    std::function<void(int saturation, int value)> changed;

    void set(int hue, int saturation, int value)
    {
        hue_ = hue;
        saturation_ = saturation;
        value_ = value;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const QRect r = rect();
        p.fillRect(r, QColor::fromHsv(hue_, 255, 255));
        QLinearGradient white(r.topLeft(), r.topRight());
        white.setColorAt(0, QColor(255, 255, 255, 255));
        white.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(r, white);
        QLinearGradient black(r.topLeft(), r.bottomLeft());
        black.setColorAt(0, QColor(0, 0, 0, 0));
        black.setColorAt(1, QColor(0, 0, 0, 255));
        p.fillRect(r, black);
        const QPoint at(posOf(saturation_, width(), 255), posOf(255 - value_, height(), 255));
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::black, 3));
        p.drawEllipse(at, 10, 10);
        p.setPen(QPen(Qt::white, 1.5));
        p.drawEllipse(at, 10, 10);
    }

    void mousePressEvent(QMouseEvent* ev) override { pick(ev->position().toPoint()); }
    void mouseMoveEvent(QMouseEvent* ev) override
    {
        if (ev->buttons() & Qt::LeftButton)
            pick(ev->position().toPoint());
    }

private:
    void pick(QPoint pos)
    {
        if (changed)
            changed(valueAt(pos.x(), width(), 255), 255 - valueAt(pos.y(), height(), 255));
    }

    int hue_ = 0;
    int saturation_ = 0;
    int value_ = 0;
};

// Barra de matiz ou de alfa, da altura de um dedo.
class TouchSlider : public QWidget
{
public:
    TouchSlider(const char* name, int max, QWidget* parent)
        : QWidget(parent)
        , max_(max)
    {
        setObjectName(QLatin1String(name));
        setFixedHeight(kTouchTarget);
        setMinimumWidth(160);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    std::function<void(int value)> changed;

    void set(int value, QColor color)
    {
        value_ = value;
        color_ = color;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const QRect r = rect().adjusted(0, 6, 0, -6);
        QLinearGradient g(r.topLeft(), r.topRight());
        if (max_ == 359) { // matiz
            for (int h = 0; h <= 6; ++h)
                g.setColorAt(h / 6.0, QColor::fromHsv(std::min(h * 60, 359), 255, 255));
        } else { // alfa da cor atual
            paintChecker(p, r);
            QColor clear = color_;
            clear.setAlpha(0);
            QColor solid = color_;
            solid.setAlpha(255);
            g.setColorAt(0, clear);
            g.setColorAt(1, solid);
        }
        p.fillRect(r, g);
        const int x = posOf(value_, width(), max_);
        p.fillRect(QRect(x - 3, 0, 6, height()), Qt::black);
        p.fillRect(QRect(x - 1, 2, 2, height() - 4), Qt::white);
    }

    void mousePressEvent(QMouseEvent* ev) override { pick(ev->position().toPoint()); }
    void mouseMoveEvent(QMouseEvent* ev) override
    {
        if (ev->buttons() & Qt::LeftButton)
            pick(ev->position().toPoint());
    }

private:
    void pick(QPoint pos)
    {
        if (changed)
            changed(valueAt(pos.x(), width(), max_));
    }

    int max_;
    int value_ = 0;
    QColor color_;
};

// Quadrado com uma cor (a antiga pode ser tocada para voltar a ela).
class TouchColorSwatch : public QWidget
{
public:
    TouchColorSwatch(const char* name, QWidget* parent)
        : QWidget(parent)
    {
        setObjectName(QLatin1String(name));
        setFixedSize(kTouchTarget, kTouchTarget);
    }

    std::function<void()> clicked;

    void setColor(QRgb c)
    {
        color_ = c;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        paintChecker(p, rect());
        p.fillRect(rect(), QColor::fromRgba(color_));
        p.setPen(palette().color(QPalette::WindowText));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }

    void mouseReleaseEvent(QMouseEvent* ev) override
    {
        if (clicked && rect().contains(ev->position().toPoint()))
            clicked();
    }

private:
    QRgb color_ = 0;
};

TouchColorDialog::TouchColorDialog(QRgb initial, const QString& title, QWidget* parent)
    : QDialog(parent)
    , initial_(initial)
{
    setWindowTitle(title);
    square_ = new TouchSvSquare(this);
    hueBar_ = new TouchSlider("hue-bar", 359, this);
    alphaBar_ = new TouchSlider("alpha-bar", 255, this);
    oldColor_ = new TouchColorSwatch("old-color", this);
    oldColor_->setToolTip(tr("Cor anterior: toque para voltar a ela"));
    newColor_ = new TouchColorSwatch("new-color", this);
    hex_ = new QLineEdit(this);
    hex_->setObjectName(QStringLiteral("hex-field"));
    hex_->setToolTip(tr("#rrggbb ou #rrggbbaa"));
    hex_->setInputMethodHints(Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);

    square_->changed = [this](int s, int v) { setHsva(hue_, s, v, alpha_); };
    hueBar_->changed = [this](int h) { setHsva(h, saturation_, value_, alpha_); };
    alphaBar_->changed = [this](int a) { setHsva(hue_, saturation_, value_, a); };
    oldColor_->clicked = [this] { setColor(initial_); };
    connect(hex_, &QLineEdit::editingFinished, this, &TouchColorDialog::applyHex);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("OK"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* row = new QHBoxLayout;
    row->setSpacing(kTouchSpacing);
    row->addWidget(oldColor_);
    row->addWidget(newColor_);
    row->addWidget(hex_, 1);
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(kTouchSpacing);
    layout->addWidget(square_, 1);
    layout->addWidget(hueBar_);
    layout->addWidget(alphaBar_);
    layout->addLayout(row);
    layout->addWidget(buttons);
    enlargeForTouch(this);

    oldColor_->setColor(initial_);
    setColor(initial_);
}

TouchColorDialog::~TouchColorDialog()
{
    hex_->disconnect(this); // o campo perde o foco ao ser destruído e avisaria um diálogo já pela metade
}

QRgb TouchColorDialog::color() const
{
    return color_.rgba();
}

void TouchColorDialog::setColor(QRgb c)
{
    color_ = QColor::fromRgba(c); // exata; as barras mostram a versão HSV
    if (color_.hsvHue() >= 0)     // cinza: mantém a matiz que estava
        hue_ = color_.hsvHue();
    saturation_ = color_.hsvSaturation();
    value_ = color_.value();
    alpha_ = color_.alpha();
    refresh();
}

void TouchColorDialog::setHsva(int hue, int saturation, int value, int alpha)
{
    hue_ = hue;
    saturation_ = saturation;
    value_ = value;
    alpha_ = alpha;
    color_ = QColor::fromHsv(hue_, saturation_, value_, alpha_);
    refresh();
}

void TouchColorDialog::refresh()
{
    square_->set(hue_, saturation_, value_);
    hueBar_->set(hue_, QColor::fromHsv(hue_, 255, 255));
    alphaBar_->set(alpha_, color_);
    newColor_->setColor(color_.rgba());
    hex_->setText(formatHex(color_.rgba()));
}

void TouchColorDialog::applyHex()
{
    if (const auto c = parseHex(hex_->text()))
        setColor(*c);
    else
        refresh(); // inválido: volta ao texto da cor atual
}

std::optional<QRgb> pickColor(QRgb initial, QWidget* parent, const QString& title)
{
    if (touchUi()) {
        TouchColorDialog dialog(initial, title, parent);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.color();
    }
    const QColor c = QColorDialog::getColor(QColor::fromRgba(initial), parent, title, QColorDialog::ShowAlphaChannel);
    if (!c.isValid())
        return std::nullopt;
    return c.rgba();
}

void paintColorButton(QPushButton* button, QRgb color)
{
    button->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; border: 1px solid #888; "
                                         "border-image: none; padding: 0; min-height: 0; }")
                              .arg(QColor::fromRgba(color).name(QColor::HexArgb)));
}
