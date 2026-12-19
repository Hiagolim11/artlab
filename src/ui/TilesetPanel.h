#pragma once

#include <QWidget>

#include <vector>

class Document;
class QListWidget;
class QPushButton;

// Painel Tileset: as peças do sprite (miniaturas) e os terrenos. Escolher uma peça ou um terreno define o que o
// Pincel de peça e o Pincel de terreno pintam. Nova peça e Apagar peça mudam o documento direto (TilemapOps);
// importar, criar terreno, criar peça da seleção e animar pedem à janela (sinais), que pergunta o que falta.
class TilesetPanel : public QWidget
{
    Q_OBJECT
public:
    explicit TilesetPanel(QWidget* parent = nullptr);

    void setDocument(Document* doc); // nullptr permitido
    void setCurrentLayer(int layer);
    // Quadro da linha do tempo: as miniaturas mostram o quadro de cada peça nele.
    void setCurrentFrame(int frame);
    int currentTile() const { return currentTile_; }
    int currentTerrain() const { return currentTerrain_; }

signals:
    void tileChosen(int tile);
    void terrainChosen(int terrain);
    void importRequested();
    void terrainRequested();
    void tileFromSelectionRequested();
    void animateTileRequested(int tile);
    void animateTerrainRequested(int terrain);

private:
    void refresh();      // listas inteiras (estrutura mudou)
    void refreshIcons(); // só as miniaturas das peças que mudaram
    void scheduleIcons();
    void updateButtons();
    void chooseTile(int tile);
    void chooseTerrain(int terrain);

    Document* doc_ = nullptr;
    int layer_ = -1;
    int currentTile_ = -1;
    int currentTerrain_ = -1;
    int frame_ = 0;
    bool iconsPending_ = false;
    std::vector<qint64> iconKeys_; // cacheKey da imagem mostrada de cada peça na última miniatura
    QListWidget* tiles_ = nullptr;
    QListWidget* terrains_ = nullptr;
    QPushButton* add_ = nullptr;
    QPushButton* fromSelection_ = nullptr;
    QPushButton* delete_ = nullptr;
    QPushButton* import_ = nullptr;
    QPushButton* addTerrain_ = nullptr;
    QPushButton* animate_ = nullptr;
    QPushButton* stop_ = nullptr;
    QPushButton* animateTerrain_ = nullptr;
};
