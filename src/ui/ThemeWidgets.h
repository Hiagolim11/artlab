#pragma once

#include "Theme.h"

#include <QPixmap>
#include <QPointer>
#include <QWidget>

class QDockWidget;
class QToolButton;

// Intensidade do brilho pulsante (ferramenta e quadro ativos): Desligados → 1 (fixo);
// senão 0,55 + 0,45·(0,5 + 0,5·sen(2π·t/1,6)).
qreal pulseIntensity(double seconds, EffectsLevel level);

// Barra de título temática de um dock: placa (title.png em 9-slice), caveira opcional, título na
// fonte de título com a primeira letra na cor do tema. Botões "floatButton" e "closeButton".
// Arrastar o título move o dock; duplo clique solta ou prende.
class DockTitleBar : public QWidget
{
    Q_OBJECT
public:
    explicit DockTitleBar(QDockWidget* dock); // torna-se a barra de título do dock
    void setTheme(const Theme& theme);
    QSize sizeHint() const override;          // altura max(28, headSize + 10)
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* ev) override;

private:
    QFont titleFont() const;

    QDockWidget* dock_;
    QToolButton* floatButton_;
    QToolButton* closeButton_;
    Theme theme_;
    bool hasTheme_ = false;
    QPixmap title_, skull_;
};

// Logo do programa: caveira entre duas tochas e "ArtLab" em accent2 com brilho, na fonte de título.
class LogoWidget : public QWidget
{
    Q_OBJECT
public:
    explicit LogoWidget(QWidget* parent = nullptr);
    void setTheme(const Theme& theme);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* ev) override;

private:
    QFont logoFont() const;

    Theme theme_;
    bool hasTheme_ = false;
    QPixmap skull_;
};

// Borda brilhante sobre um widget alvo (a ferramenta ativa). Transparente ao mouse.
// O alvo precisa estar dentro do pai do overlay.
class PulseOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit PulseOverlay(QWidget* parent);
    void setTarget(QWidget* target); // segue a geometria do alvo (2 px para fora); nullptr esconde
    QWidget* target() const { return target_; }
    void setColor(const QColor& color);
    void setIntensity(qreal intensity); // 0–1, limitado
    qreal intensity() const { return intensity_; }

protected:
    bool eventFilter(QObject* watched, QEvent* ev) override;
    void paintEvent(QPaintEvent* ev) override;

private:
    void follow();

    QPointer<QWidget> target_;
    QColor color_ = QColor(0xf2, 0xa4, 0x3c);
    qreal intensity_ = 1.0;
};
