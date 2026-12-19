#pragma once

#include "PaletteVariants.h"

#include <QDialog>
#include <QList>

#include <functional>
#include <optional>
#include <vector>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;
class QWidget;

// Imagem › Variações de paleta…: lista das variações (Nova, Duplicar, Apagar) e, para a escolhida, o nome e uma
// tabela com cada cor da paleta (coluna 0) e a cor dela na variação (coluna 1, clicar escolhe). "Restaurar" volta a
// linha escolhida para a cor da paleta. variants() devolve a lista editada, cada uma passada por cleanVariant.
// objectNames: variantList, variantAdd, variantDuplicate, variantRemove, variantName, variantColors, variantReset,
// variantHint.
class PaletteVariantsDialog : public QDialog
{
    Q_OBJECT
public:
    PaletteVariantsDialog(const std::vector<PaletteVariant>& variants, const QList<QRgb>& palette, int current,
                          QWidget* parent = nullptr);

    std::vector<PaletteVariant> variants() const;

    // Escolha da cor na variação (recebe a cor atual); nullopt = cancelou. Padrão: pickColor.
    std::function<std::optional<QRgb>(QRgb)> askColor;

private:
    PaletteVariant* currentVariant();
    QString listText(int row) const;
    void showCurrent(); // nome e tabela ← variação escolhida
    void refreshColors();
    void setSwap(QRgb from, QRgb to); // to == from tira a troca
    void onCellClicked(int row, int column);
    void resetRow();
    void addVariant(PaletteVariant variant);
    void removeVariant();
    void updateButtons();

    std::vector<PaletteVariant> variants_;
    QList<QRgb> palette_;
    bool loading_ = false;

    QListWidget* list_ = nullptr;
    QPushButton* add_ = nullptr;
    QPushButton* duplicate_ = nullptr;
    QPushButton* remove_ = nullptr;
    QLineEdit* name_ = nullptr;
    QTableWidget* colors_ = nullptr;
    QPushButton* reset_ = nullptr;
    QLabel* hint_ = nullptr;
};
