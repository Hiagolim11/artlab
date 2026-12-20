#include "LicensesDialog.h"

#include "DialogPresentation.h"

#include <QDialogButtonBox>
#include <QFile>
#include <QFontDatabase>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

LicensesDialog::LicensesDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Licenças"));
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("license-list"));
    const std::pair<QString, const char*> entries[] = {
        {tr("Componentes de terceiros (resumo)"), "TERCEIROS.txt"},
        {tr("Qt — LGPL 3.0"), "LGPL-3.0.txt"},
        {tr("GNU GPL 3.0"), "GPL-3.0.txt"},
        {tr("Pixelify Sans — OFL 1.1"), "OFL-PixelifySans.txt"},
        {tr("Jacquard 24 — OFL 1.1"), "OFL-Jacquard24.txt"},
        {tr("Jacquarda Bastarda 9 — OFL 1.1"), "OFL-JacquardaBastarda9.txt"},
        {tr("miniz — MIT"), "miniz-LICENSE.txt"},
        {tr("QtKeychain — BSD-3-Clause"), "qtkeychain-LICENSE.txt"},
    };
    for (const auto& [name, file] : entries) {
        auto* item = new QListWidgetItem(name, list_);
        item->setData(Qt::UserRole, QStringLiteral(":/licenses/") + QLatin1String(file));
    }

    text_ = new QPlainTextEdit(this);
    text_->setObjectName(QStringLiteral("license-text"));
    text_->setReadOnly(true);
    text_->setFont(QFontDatabase::systemFont(QFontDatabase::GeneralFont)); // texto longo: fonte legível
    text_->setLineWrapMode(QPlainTextEdit::WidgetWidth);

    splitter_ = new QSplitter(Qt::Horizontal, this);
    splitter_->addWidget(list_);
    splitter_->addWidget(text_);
    splitter_->setStretchFactor(1, 1);
    splitter_->setChildrenCollapsible(false);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->button(QDialogButtonBox::Close)->setText(tr("Fechar"));
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter_, 1);
    layout->addWidget(buttons);

    connect(list_, &QListWidget::currentRowChanged, this, &LicensesDialog::showLicense);
    list_->setCurrentRow(0);
    resize(820, 560);
}

void LicensesDialog::resizeEvent(QResizeEvent* ev)
{
    QDialog::resizeEvent(ev);
    // Tela estreita (celular em pé): a lista em cima do texto.
    splitter_->setOrientation(width() < 600 ? Qt::Vertical : Qt::Horizontal);
}

void LicensesDialog::showLicense(int row)
{
    const QListWidgetItem* item = list_->item(row);
    if (!item)
        return;
    QFile f(item->data(Qt::UserRole).toString());
    text_->setPlainText(f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll())
                                                    : tr("Não foi possível ler esta licença."));
    text_->moveCursor(QTextCursor::Start);
}
