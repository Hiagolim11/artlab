#include "ShortcutsDialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "DialogPresentation.h"

namespace {

QString nativeText(const QList<QKeySequence>& keys)
{
    return QKeySequence::listToString(keys, QKeySequence::NativeText);
}

} // namespace

ShortcutsDialog::ShortcutsDialog(const QList<ShortcutEntry>& entries, QWidget* parent)
    : QDialog(parent)
    , entries_(entries)
{
    setWindowTitle(tr("Atalhos de teclado"));

    filter_ = new QLineEdit(this);
    filter_->setObjectName(QStringLiteral("shortcutFilter"));
    filter_->setPlaceholderText(tr("Procurar comando ou atalho…"));
    filter_->setClearButtonEnabled(true);
    connect(filter_, &QLineEdit::textChanged, this, &ShortcutsDialog::applyFilter);

    table_ = new QTableWidget(int(entries_.size()), 2, this);
    table_->setObjectName(QStringLiteral("shortcutTable"));
    table_->setHorizontalHeaderLabels({tr("Comando"), tr("Atalho")});
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int row = 0; row < int(entries_.size()); ++row) {
        table_->setItem(row, 0, new QTableWidgetItem(entries_[row].id));
        table_->setItem(row, 1, new QTableWidgetItem);
        refreshRow(row);
    }
    connect(table_, &QTableWidget::currentCellChanged, this, &ShortcutsDialog::onRowChanged);

    edit_ = new QKeySequenceEdit(this);
    edit_->setObjectName(QStringLiteral("shortcutEdit"));
    edit_->setMaximumSequenceLength(1);
    edit_->setToolTip(tr("Clique e aperte a combinação de teclas"));
    connect(edit_, &QKeySequenceEdit::editingFinished, this, &ShortcutsDialog::onEditFinished);

    clear_ = new QPushButton(tr("Limpar"), this);
    clear_->setObjectName(QStringLiteral("clearShortcut"));
    clear_->setToolTip(tr("Deixa o comando sem atalho"));
    connect(clear_, &QPushButton::clicked, this, [this] {
        if (currentRow() >= 0)
            setCurrent(currentRow(), {});
    });
    default_ = new QPushButton(tr("Padrão"), this);
    default_->setObjectName(QStringLiteral("defaultShortcut"));
    default_->setToolTip(tr("Volta o atalho original deste comando"));
    connect(default_, &QPushButton::clicked, this, [this] {
        const int row = currentRow();
        if (row >= 0)
            setCurrent(row, entries_[row].defaults);
    });
    auto* resetAll = new QPushButton(tr("Restaurar todos"), this);
    resetAll->setObjectName(QStringLiteral("resetAllShortcuts"));
    resetAll->setToolTip(tr("Volta todos os atalhos originais"));
    connect(resetAll, &QPushButton::clicked, this, [this] {
        for (int row = 0; row < int(entries_.size()); ++row) {
            entries_[row].current = entries_[row].defaults;
            refreshRow(row);
        }
        conflict_->clear();
        onRowChanged();
    });

    conflict_ = new QLabel(this);
    conflict_->setObjectName(QStringLiteral("shortcutConflict"));

    auto* editRow = new QHBoxLayout;
    editRow->addWidget(new QLabel(tr("Atalho"), this));
    editRow->addWidget(edit_, 1);
    editRow->addWidget(clear_);
    editRow->addWidget(default_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    buttons->addButton(resetAll, QDialogButtonBox::ResetRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addWidget(filter_);
    layout->addWidget(table_, 1);
    layout->addLayout(editRow);
    layout->addWidget(conflict_);
    addDialogButtons(this, buttons);
    resize(520, 560);
    onRowChanged();
}

int ShortcutsDialog::currentRow() const
{
    const int row = table_->currentRow();
    return row >= 0 && row < int(entries_.size()) ? row : -1;
}

void ShortcutsDialog::refreshRow(int row)
{
    table_->item(row, 1)->setText(nativeText(entries_[row].current));
}

void ShortcutsDialog::setCurrent(int row, const QList<QKeySequence>& keys)
{
    QStringList takenFrom;
    for (int other = 0; other < int(entries_.size()); ++other) {
        if (other == row)
            continue;
        QList<QKeySequence>& theirs = entries_[other].current;
        const qsizetype before = theirs.size();
        theirs.removeIf([&keys](const QKeySequence& k) { return keys.contains(k); });
        if (theirs.size() != before) {
            refreshRow(other);
            takenFrom << entries_[other].id;
        }
    }
    entries_[row].current = keys;
    refreshRow(row);
    conflict_->setText(takenFrom.isEmpty() ? QString() : tr("Tirado de %1").arg(takenFrom.join(QStringLiteral(", "))));
    onRowChanged();
}

void ShortcutsDialog::onRowChanged()
{
    const int row = currentRow();
    clear_->setEnabled(row >= 0);
    default_->setEnabled(row >= 0);
    edit_->setEnabled(row >= 0);
    syncing_ = true;
    edit_->setKeySequence(row >= 0 && !entries_[row].current.isEmpty() ? entries_[row].current.first()
                                                                      : QKeySequence());
    syncing_ = false;
}

void ShortcutsDialog::onEditFinished()
{
    const int row = currentRow();
    if (syncing_ || row < 0)
        return;
    const QKeySequence key = edit_->keySequence();
    const QList<QKeySequence> keys = key.isEmpty() ? QList<QKeySequence>{} : QList<QKeySequence>{key};
    if (keys == entries_[row].current)
        return;
    setCurrent(row, keys);
}

void ShortcutsDialog::applyFilter(const QString& text)
{
    const QString needle = text.trimmed();
    for (int row = 0; row < int(entries_.size()); ++row) {
        const ShortcutEntry& e = entries_[row];
        const bool match = needle.isEmpty() || e.id.contains(needle, Qt::CaseInsensitive)
                           || nativeText(e.current).contains(needle, Qt::CaseInsensitive)
                           || QKeySequence::listToString(e.current, QKeySequence::PortableText)
                                  .contains(needle, Qt::CaseInsensitive);
        table_->setRowHidden(row, !match);
    }
}
