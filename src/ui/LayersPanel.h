#pragma once

#include <QSet>
#include <QWidget>

class Document;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSlider;
class QLabel;
class QComboBox;

// Painel Camadas: a camada de cima na primeira linha. Caixa = visível, duplo clique renomeia,
// arrastar reordena; botões para criar, duplicar, apagar, mover, mesclar, agrupar, travar, opacidade e modo de
// mistura. A linha de um grupo aparece em negrito com uma seta que recolhe as camadas dele (recuadas).
class LayersPanel : public QWidget
{
    Q_OBJECT
public:
    explicit LayersPanel(QWidget* parent = nullptr);

    void setDocument(Document* doc); // nullptr permitido; camada atual volta a 0
    int currentLayer() const { return current_; }
    void setCurrentLayer(int layer);

signals:
    void currentLayerChanged(int layer);

private:
    int layerCount() const;
    int rowForLayer(int layer) const { return layerCount() - 1 - layer; }
    int layerForRow(int row) const { return layerCount() - 1 - row; }
    void rebuild();
    void updateControls();
    void onLayersChanged();
    void onItemChanged(QListWidgetItem* item);
    void onCurrentRowChanged(int row);
    void onRowsMoved(int start, int destination);
    bool eventFilter(QObject* watched, QEvent* event) override;
    void applyCollapsed();

    Document* doc_ = nullptr;
    int current_ = 0;
    bool syncing_ = false; // a lista está sendo refeita ou movida por nós
    bool rebuildPending_ = false;
    QListWidget* list_ = nullptr;
    QPushButton* lockButton_ = nullptr;
    QSlider* opacitySlider_ = nullptr;
    QLabel* opacityValue_ = nullptr;
    QPushButton* addButton_ = nullptr;
    QPushButton* duplicateButton_ = nullptr;
    QPushButton* deleteButton_ = nullptr;
    QPushButton* upButton_ = nullptr;
    QPushButton* downButton_ = nullptr;
    QPushButton* mergeButton_ = nullptr;
    QPushButton* groupButton_ = nullptr;
    QComboBox* blendCombo_ = nullptr;
    QSet<int> collapsed_; // números dos grupos recolhidos (só na tela)
};
