#pragma once

#include "Export.h"

#include <QDialog>

#include <functional>

class QCheckBox;
class QComboBox;
class QFormLayout;
class QGroupBox;
class QLabel;
class QLayout;
class QLineEdit;
class QPushButton;
class QSpinBox;
class Sprite;

struct ExportRequest
{
    ExportKind kind = ExportKind::Spritesheet;
    QString path;
    ExportOptions options;
    SheetOptions sheet;

    bool operator==(const ExportRequest&) const = default;
};

// "Exportar": tipo (spritesheet, GIF, PNGs soltos), arquivo, escala, camadas, intervalo de
// quadros e disposição da folha, com o tamanho do resultado.
class ExportDialog : public QDialog
{
    Q_OBJECT
public:
    ExportDialog(const Sprite& sprite, const ExportRequest& initial, QWidget* parent = nullptr);

    // O intervalo sai sempre explícito (lastFrame nunca é -1).
    ExportRequest request() const;

    // Compartilhar (Android): sem campo de arquivo, OK vira "Compartilhar"; request().path fica vazio.
    void setShareMode(bool on);
    // Exportar no Android: o arquivo é escolhido depois, pelo seletor do sistema; sem campo de arquivo.
    void setFileChosenLater(bool on);

    // Botão "Escolher…": devolve o caminho escolhido ou "" se cancelou. Padrão: QFileDialog.
    std::function<QString(const QString& suggested, ExportKind kind)> askPath;

private:
    ExportKind kind() const;
    void onKindChanged();
    void browse();
    void updateState();
    void setPathHidden(bool hidden, const QString& okText);

    const Sprite& sprite_;
    QComboBox* kind_ = nullptr;
    QLineEdit* path_ = nullptr;
    QSpinBox* scale_ = nullptr;
    QCheckBox* visibleOnly_ = nullptr;
    QSpinBox* from_ = nullptr;
    QSpinBox* to_ = nullptr;
    QGroupBox* sheetGroup_ = nullptr;
    QComboBox* layout_ = nullptr;
    QSpinBox* columns_ = nullptr;
    QSpinBox* spacing_ = nullptr;
    QLabel* size_ = nullptr;
    QPushButton* ok_ = nullptr;
    QFormLayout* form_ = nullptr;
    QLayout* pathRow_ = nullptr;
    bool pathHidden_ = false;
};
