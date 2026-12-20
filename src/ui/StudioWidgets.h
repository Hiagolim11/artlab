#pragma once

#include "StudioOps.h"

#include <QListWidget>
#include <QTimer>
#include <QWidget>

#include <vector>

// Prévia do Estúdio: toca os quadros em laço no tempo dado, ampliados em número inteiro e centrados, com fundo
// xadrez. Um quadro só fica parado.
class StudioPreview : public QWidget
{
    Q_OBJECT
public:
    explicit StudioPreview(QWidget* parent = nullptr);

    void setFrames(std::vector<QImage> frames, int frameMs);
    int frameCount() const { return int(frames_.size()); }
    int currentFrame() const { return index_; }
    QSize sizeHint() const override { return {240, 240}; }
    QSize minimumSizeHint() const override { return {96, 96}; }

protected:
    void paintEvent(QPaintEvent* ev) override;

private:
    std::vector<QImage> frames_;
    int index_ = 0;
    QTimer timer_;
};

// Lista das tomadas: miniatura do primeiro quadro e "nome · origem · Nq".
class TakesList : public QListWidget
{
    Q_OBJECT
public:
    explicit TakesList(QWidget* parent = nullptr);

    // Refaz a lista; seleciona `select` (ou nada, com −1).
    void setTakes(const std::vector<StudioTake>& takes, int select);
    static QString label(const StudioTake& take);
};
