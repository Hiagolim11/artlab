#pragma once

#include "AnimationPlayer.h"

#include <QImage>
#include <QList>
#include <QWidget>

class Document;
class PreviewView;
class QPushButton;
class QSpinBox;

// Painel Prévia: toca a animação em loop, ampliada por um fator inteiro (1–8) sem suavização,
// sem depender do quadro que está sendo editado. Guarda o composto de cada quadro e só refaz
// os que mudaram.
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
    int shownFrame() const { return player_.frame(); }

private:
    friend class PreviewView;

    const QImage& frameImage(int frame);
    void invalidateAll();
    void paintView(QPainter& p, const QRect& area);

    Document* doc_ = nullptr;
    AnimationPlayer player_;
    int scale_ = 2;
    QList<QImage> cache_; // composto por quadro; nulo = refazer
    PreviewView* view_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QSpinBox* scaleSpin_ = nullptr;
};
