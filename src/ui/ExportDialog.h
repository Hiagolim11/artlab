#pragma once

#include "Export.h"

#include <QDialog>

#include <functional>

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class Sprite;

enum class ExportKind { Spritesheet, Gif, PngSequence };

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

    // Botão "Escolher…": devolve o caminho escolhido ou "" se cancelou. Padrão: QFileDialog.
    std::function<QString(const QString& suggested, ExportKind kind)> askPath;

private:
    ExportKind kind() const;
    void onKindChanged();
    void browse();
    void updateState();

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
};
