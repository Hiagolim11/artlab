#pragma once

#include <QList>
#include <QWidget>

class Document;
class QCheckBox;
class QLabel;
class QPainter;
class QPushButton;
class QSpinBox;
class TimelineGrid;

// Painel Quadros: grade camadas × quadros (a camada de cima primeiro), com os números dos quadros
// no cabeçalho e, acima dele, a faixa das tags de animação (clicar numa tag emite tagClicked). Clique escolhe camada e quadro; Shift/Ctrl+clique seleciona vários quadros;
// arrastar um cabeçalho reordena. Botões de quadro, tocar, duração e onion skin.
class TimelinePanel : public QWidget
{
    Q_OBJECT
public:
    explicit TimelinePanel(QWidget* parent = nullptr);

    void setDocument(Document* doc); // nullptr permitido; atual volta à camada 0, quadro 0
    int currentFrame() const { return frame_; }
    void setCurrentFrame(int f); // limita; a seleção de quadros vira só o atual
    int currentLayer() const { return layer_; }
    void setCurrentLayer(int l);
    QList<int> selectedFrames() const { return selected_; } // ordenados; sempre contém o atual
    // Em coordenadas do filho "timelineGrid"; vazio fora da faixa.
    QRect cellRect(int layer, int frame) const;
    QRect headerRect(int frame) const;
    QRect tagRect(int index) const; // barra da tag na faixa de cima; vazio se a tag não existe
    // Brilho do quadro atual (cabeçalho e contorno), 0–1. Cores vêm da paleta do app.
    void setPulse(qreal intensity);
    void setPlaying(bool playing); // só atualiza o botão, sem emitir

signals:
    void currentFrameChanged(int frame);
    void currentLayerChanged(int layer);
    void playToggled(bool play);
    void tagClicked(int index);

private:
    friend class TimelineGrid;

    int frameCount() const;
    int layerCount() const;
    int frameAtX(int x) const;     // −1 fora das colunas
    int layerAtY(int y) const;     // −1 no cabeçalho ou fora
    QSize gridSize() const;
    void select(int frame, QList<int> selection);
    void gridPressed(QPoint pos, Qt::KeyboardModifiers mods);
    void gridMoved(QPoint pos);
    void gridReleased(QPoint pos);
    void paintGrid(QPainter& p);
    void onFramesChanged();
    void onLayersChanged();
    void updateControls();
    void applyOnion();
    void moveCurrentBy(int delta);

    Document* doc_ = nullptr;
    int frame_ = 0;
    int tagBar_ = 16; // altura da faixa de tags (maior no modo toque)
    int header_ = 18; // altura do cabeçalho dos quadros (maior no modo toque)
    int cell_ = 20;   // lado da célula (48 no modo toque)
    int layer_ = 0;
    qreal pulse_ = 1.0;
    int anchor_ = 0; // de onde o Shift+clique estende
    QList<int> selected_{0};
    int dragFrom_ = -1;
    int dragTo_ = -1;
    bool syncing_ = false;

    TimelineGrid* grid_ = nullptr;
    QPushButton* addButton_ = nullptr;
    QPushButton* duplicateButton_ = nullptr;
    QPushButton* deleteButton_ = nullptr;
    QPushButton* leftButton_ = nullptr;
    QPushButton* rightButton_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QSpinBox* durationSpin_ = nullptr;
    QLabel* fpsLabel_ = nullptr;
    QCheckBox* onionCheck_ = nullptr;
    QSpinBox* onionBeforeSpin_ = nullptr;
    QSpinBox* onionAfterSpin_ = nullptr;
    QSpinBox* onionOpacitySpin_ = nullptr;
};
