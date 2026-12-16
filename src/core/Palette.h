#pragma once

#include <QList>
#include <QRgb>

class Palette
{
public:
    static Palette defaultPalette();

    const QList<QRgb>& colors() const { return colors_; }
    void setColors(QList<QRgb> colors) { colors_ = std::move(colors); }

private:
    QList<QRgb> colors_;
};
