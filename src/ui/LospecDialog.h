#pragma once

#include <QDialog>

class QLineEdit;
class QPushButton;

// Arquivo › Importar paleta do Lospec: o nome ou o link da paleta. "Importar" só liga com um nome
// válido (lospecSlug). objectName: lospecSlug.
class LospecDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LospecDialog(QWidget* parent = nullptr);

    QString slug() const; // "" se o campo não tem um nome válido

private:
    QLineEdit* field_ = nullptr;
    QPushButton* ok_ = nullptr;
};
