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

// ExportRequest::tag: −1 = o intervalo de/até; ≥ 0 = só essa tag; kExportEachTag = cada tag num arquivo.
constexpr int kExportEachTag = -2;
// ExportRequest::variant: −1 = cores originais; ≥ 0 = essa variação de paleta; kExportEachVariant = o original e
// cada variação num arquivo (variantExportPaths).
constexpr int kExportEachVariant = -2;

struct ExportRequest
{
    ExportKind kind = ExportKind::Spritesheet;
    QString path;
    ExportOptions options;
    SheetOptions sheet;
    int tag = -1;
    int variant = -1;

    bool operator==(const ExportRequest&) const = default;
};

// "Exportar": tipo (spritesheet, GIF, PNGs soltos), arquivo, escala, camadas, quadros (intervalo,
// uma tag ou cada tag num arquivo), paleta (original, uma variação ou cada uma num arquivo) e disposição da folha,
// com o tamanho do resultado.
class ExportDialog : public QDialog
{
    Q_OBJECT
public:
    ExportDialog(const Sprite& sprite, const ExportRequest& initial, QWidget* parent = nullptr);

    // O intervalo sai sempre explícito (lastFrame nunca é -1); com uma tag, é o da tag.
    ExportRequest request() const;

    // Botão "Escolher…": devolve o caminho escolhido ou "" se cancelou. Padrão: QFileDialog.
    std::function<QString(const QString& suggested, ExportKind kind)> askPath;

private:
    ExportKind kind() const;
    void onKindChanged();
    void browse();
    void onFramesChanged();
    void updateState();
    int selectedTag() const;
    int selectedVariant() const;

    const Sprite& sprite_;
    QComboBox* kind_ = nullptr;
    QLineEdit* path_ = nullptr;
    QSpinBox* scale_ = nullptr;
    QCheckBox* visibleOnly_ = nullptr;
    QComboBox* frames_ = nullptr;
    QComboBox* palette_ = nullptr;
    QSpinBox* from_ = nullptr;
    QSpinBox* to_ = nullptr;
    QGroupBox* sheetGroup_ = nullptr;
    QComboBox* layout_ = nullptr;
    QSpinBox* columns_ = nullptr;
    QSpinBox* spacing_ = nullptr;
    QLabel* size_ = nullptr;
    QPushButton* ok_ = nullptr;
};
