#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRegion>

#include <memory>

class Document;

// Conteúdo "solto" sobre a cel: vem de levantar a seleção (mover) ou de colar.
// Enquanto existe, a cel mostra a base com o conteúdo por cima (SourceOver) na posição atual;
// nada entra no desfazer até commit(). cancel() devolve cel e seleção ao estado de antes.
class FloatingSelection
{
public:
    // Levanta a seleção (ou a cel inteira, sem seleção): só os pixels do formato saem do lugar, e a
    // seleção acompanha o conteúdo. nullptr se a camada não pode ser editada ou a cel é nula.
    static std::unique_ptr<FloatingSelection> lift(Document& doc, int layer, int frame);
    // Cola `image` com o canto em topLeft. nullptr se a camada não pode ser editada ou a imagem é nula.
    static std::unique_ptr<FloatingSelection> paste(Document& doc, int layer, int frame, const QImage& image,
                                                    QPoint topLeft);

    ~FloatingSelection(); // confirma se não houve commit nem cancel
    FloatingSelection(const FloatingSelection&) = delete;
    FloatingSelection& operator=(const FloatingSelection&) = delete;

    QPoint position() const { return pos_; }
    QRect rect() const { return QRect(pos_, content_.size()); } // pode passar do sprite
    int layer() const { return layer_; }

    void moveTo(QPoint topLeft);
    bool commit(); // um passo "Mover" ou "Colar"; false se nada mudou
    void cancel();

private:
    FloatingSelection(Document& doc, int layer, int frame);
    void render(const QRect& previous);

    Document& doc_;
    int layer_;
    int frame_;
    bool isPaste_ = false;
    bool hadCel_ = true;
    bool trackSelection_ = false;
    bool done_ = false;
    QImage original_; // cel antes de tudo (transparente se era nula)
    QImage base_;     // original sem a origem (levantar) ou intacta (colar)
    QImage content_;
    QRect source_;    // de onde o conteúdo foi levantado (vazio ao colar)
    QPoint pos_;
    QRegion selectionBefore_;
    QRegion shape_; // formato do conteúdo, com o canto do conteúdo em (0,0)
};
