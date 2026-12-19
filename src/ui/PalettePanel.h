#pragma once

#include <QRgb>
#include <QWidget>

#include <functional>
#include <optional>

class Document;
class PaletteGrid;
class QBoxLayout;
class QPushButton;

// Painel Paleta: mostra as cores do documento em células de 16×16 (kTouchPaletteCell no modo toque). Clique escolhe a cor
// (esquerdo = primária, direito = secundária), arrastar reordena, duplo clique edita.
// Cada mudança é um passo de desfazer.
class PalettePanel : public QWidget
{
    Q_OBJECT
public:
    static constexpr int kCell = 16; // lado da célula no modo clássico

    explicit PalettePanel(QWidget* parent = nullptr);

    void setDocument(Document* doc); // nullptr permitido; acompanha paletteChanged
    void setCurrentColor(QRgb c);    // cor que "Adicionar" acrescenta (a primária)
    int selectedIndex() const { return selected_; }
    int cellSize() const { return cell_; }
    QRect cellRect(int index) const; // em coordenadas do filho "paletteGrid"; vazio se não existe

    // Pergunta a nova cor de uma célula; nullopt = cancelado. Padrão: QColorDialog com alfa.
    std::function<std::optional<QRgb>(QRgb current)> askColor;

signals:
    void colorClicked(QRgb color, bool primary);
    // O botão "Rampa…" foi clicado: a janela abre o gerador de rampa (Imagem › Gerar rampa de cores).
    void rampRequested();

private:
    friend class PaletteGrid;

    int colorCount() const;
    int columns() const;
    int indexAt(QPoint pos) const;
    void refresh();
    void cellPressed(int index, Qt::MouseButton button);
    void cellDropped(int from, int to);
    void cellDoubleClicked(int index);
    void addColor();
    void removeColor();
    void resizeEvent(QResizeEvent* ev) override;
    void arrangeTouchButtons(bool beside); // modo toque: + e − ao lado das cores ou embaixo

    Document* doc_ = nullptr;
    PaletteGrid* grid_ = nullptr;
    QPushButton* addButton_ = nullptr;
    QPushButton* removeButton_ = nullptr;
    QPushButton* rampButton_ = nullptr; // escondido no modo toque (a faixa não tem lugar)
    QBoxLayout* layout_ = nullptr;
    QBoxLayout* buttonsLayout_ = nullptr;
    int cell_ = kCell;
    QRgb current_ = qRgba(0, 0, 0, 255);
    int selected_ = -1;
};
