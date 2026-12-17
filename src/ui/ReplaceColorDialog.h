#pragma once

#include "ColorReplace.h"

#include <QDialog>

class QComboBox;
class QPushButton;
class QSpinBox;

// Imagem › Trocar cor: De (começa na cor principal), Para (secundária), tolerância e onde trocar.
// objectNames: replaceFrom, replaceTo, replaceTolerance, replaceScope.
class ReplaceColorDialog : public QDialog
{
    Q_OBJECT
public:
    ReplaceColorDialog(QRgb from, QRgb to, QWidget* parent = nullptr);

    ColorReplaceOptions options() const;

private:
    QPushButton* colorButton(const QString& objectName, const QString& tip, QRgb* color, const QString& title);
    static void paintButton(QPushButton* button, QRgb color);

    QRgb from_;
    QRgb to_;
    QSpinBox* tolerance_ = nullptr;
    QComboBox* scope_ = nullptr;
};
