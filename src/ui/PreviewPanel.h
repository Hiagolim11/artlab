#pragma once

#include "AnimationPlayer.h"

#include <QImage>
#include <QList>
#include <QWidget>

class Document;
class PreviewView;
class QComboBox;
class QPushButton;
class QSpinBox;

// Painel Prévia: toca a animação em loop, ampliada por um fator inteiro (1–8) sem suavização,
// sem depender do quadro que está sendo editado. Guarda o composto de cada quadro e só refaz
// os que mudaram. "Tocar:" escolhe todos os quadros ou uma tag (no sentido dela); a tag escolhida é
// seguida pelo nome quando as tags mudam, e some da escolha (volta a Tudo) se for apagada.
class PreviewPanel : public QWidget
{
    Q_OBJECT
public:
    explicit PreviewPanel(QWidget* parent = nullptr);

    void setDocument(Document* doc); // nullptr permitido; volta ao quadro 0 e começa a tocar
    Document* document() const { return doc_; }
    AnimationPlayer& player() { return player_; }
    int scale() const { return scale_; }
    void setScale(int s); // limitado a 1–8
    int shownFrame() const { return sequence_.value(player_.frame(), 0); } // quadro do sprite na tela
    void setTag(int index);                       // −1 (ou inválido) = Tudo; recomeça do início
    int tag() const { return tag_; }
    QList<int> sequence() const { return sequence_; } // quadros de uma volta
    // Variação de paleta mostrada (−1 = original; índice que não existe mostra o original).
    void setPaletteVariant(int index);
    int paletteVariant() const { return paletteVariant_; }

private:
    friend class PreviewView;

    const QImage& frameImage(int frame);
    void invalidateAll();
    void syncTags();
    void rebuildSequence();
    void paintView(QPainter& p, const QRect& area);

    Document* doc_ = nullptr;
    AnimationPlayer player_;
    int scale_ = 2;
    int tag_ = -1;
    int paletteVariant_ = -1;
    QString tagName_; // para achar a tag de novo quando as tags mudam
    QList<int> sequence_;
    QList<QImage> cache_; // composto por quadro; nulo = refazer
    PreviewView* view_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QSpinBox* scaleSpin_ = nullptr;
    QComboBox* tagCombo_ = nullptr;
};
