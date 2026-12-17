#pragma once

#include "Tags.h"

#include <QDialog>

class QComboBox;
class QLineEdit;
class QPushButton;

struct TagDialogResult
{
    FrameTag tag;
    bool remove = false; // "Apagar tag" (só ao editar)
};

// Quadro › Nova tag… e clique numa barra de tag: nome, cor e sentido. Os quadros (from/to) vêm de
// fora e voltam iguais. Editando, mostra "Apagar tag", que aceita o diálogo com remove = true.
// objectNames: tagName, tagColor, tagDirection, removeTag.
class TagDialog : public QDialog
{
    Q_OBJECT
public:
    TagDialog(const FrameTag& initial, bool editing, QWidget* parent = nullptr);

    TagDialogResult result() const;

private:
    void pickColor();
    void updateColorButton();

    FrameTag tag_;
    bool remove_ = false;
    QLineEdit* name_ = nullptr;
    QPushButton* color_ = nullptr;
    QComboBox* direction_ = nullptr;
};
