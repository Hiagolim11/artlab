#pragma once

#include <QDialog>
#include <QList>

#include "Shortcuts.h"

class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

// Editar › Atalhos de teclado: lista os comandos (coluna 0 = id, coluna 1 = atalho) com busca por nome ou atalho.
// O campo de atalho troca o da linha escolhida; uma combinação que já é de outro comando passa para este e o aviso
// diz de onde foi tirada. "Limpar", "Padrão" (da linha) e "Restaurar todos". entries() devolve a lista editada.
class ShortcutsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ShortcutsDialog(const QList<ShortcutEntry>& entries, QWidget* parent = nullptr);
    QList<ShortcutEntry> entries() const { return entries_; }

private:
    int currentRow() const;
    void setCurrent(int row, const QList<QKeySequence>& keys);
    void refreshRow(int row);
    void onRowChanged();
    void onEditFinished();
    void applyFilter(const QString& text);

    QList<ShortcutEntry> entries_;
    QTableWidget* table_ = nullptr;
    QKeySequenceEdit* edit_ = nullptr;
    QLabel* conflict_ = nullptr;
    QLineEdit* filter_ = nullptr;
    QPushButton* clear_ = nullptr;
    QPushButton* default_ = nullptr;
    bool syncing_ = false;
};
