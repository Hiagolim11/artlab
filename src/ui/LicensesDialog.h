#pragma once

#include <QDialog>

class QListWidget;
class QPlainTextEdit;
class QSplitter;

// Ajuda › Licenças…: a lista das licenças do ArtLab e de seus componentes (resumo dos terceiros,
// LGPL 3.0 do Qt, GPL 3.0, OFL das três fontes, MIT do miniz) e o texto da escolhida. Os textos vêm
// dos recursos ":/licenses/<arquivo>", então valem mesmo sem a pasta licenses ao lado do programa.
// objectNames: license-list, license-text.
class LicensesDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LicensesDialog(QWidget* parent = nullptr);

protected:
    void resizeEvent(QResizeEvent* ev) override;

private:
    void showLicense(int row);

    QListWidget* list_ = nullptr;
    QPlainTextEdit* text_ = nullptr;
    QSplitter* splitter_ = nullptr;
};
