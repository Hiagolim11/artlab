#pragma once

#include "TouchLayout.h"

#include <QList>
#include <QString>
#include <QWidget>

#include <utility>

class QAction;
class QBoxLayout;
class QFrame;
class QLabel;
class QScrollArea;
class QStackedWidget;
class QTimer;
class QToolButton;

// As peças que a janela de toque arruma. Os widgets e as ações são da MainWindow (os mesmos do
// modo clássico); a TouchShell só os posiciona e cria botões de toque para as ações.
struct TouchShellParts
{
    QWidget* canvas = nullptr;                   // o CanvasView
    QList<QAction*> tools;                       // ações das ferramentas, na ordem da barra
    QWidget* palette = nullptr;                  // PalettePanel (+ ColorSwatches num container)
    QList<std::pair<QString, QWidget*>> panels;  // "Camadas", "Quadros", "Prévia", "Pincel"
    QAction* menu = nullptr;                     // abre o menu ☰
    QAction* undo = nullptr;
    QAction* redo = nullptr;
    QAction* play = nullptr;
    QAction* swapColors = nullptr;               // ⇄ ao lado da paleta ("Trocar cores")
    QList<QAction*> context;                     // Recortar, Copiar, Colar, Girar, Espelhar ↔, Espelhar ↕, Confirmar, Cancelar
};

// A janela de toque: barra de cima (☰, nome, Desfazer, Refazer, Tocar), canvas, paleta, ferramentas,
// barra de contexto e painéis. Rearruma pelo tamanho (TouchLayout) sem recriar nada:
// - Em pé: tudo em faixas embaixo do canvas; um painel aberto sobe por cima dele (até 60% da altura).
// - Deitado: ferramentas numa coluna à esquerda, paleta à direita; o painel abre de lado (até 50%).
// - Tablet: coluna fixa à direita com a paleta e os painéis em abas; nada cobre o canvas.
// objectNames: touch-topbar, touch-title, touch-tools, touch-palette, touch-tabs, touch-sheet,
// touch-side, touch-context, touch-zoom.
class TouchShell : public QWidget
{
    Q_OBJECT
public:
    explicit TouchShell(const TouchShellParts& parts, QWidget* parent = nullptr);

    TouchLayout currentLayout() const { return layout_; }
    void setTitle(const QString& title);  // nome do arquivo, com • quando modificado
    void setContextVisible(bool visible); // barra de contexto (seleção ou conteúdo solto)
    bool contextVisible() const { return contextVisible_; }
    void openPanel(int index);            // -1 fecha; no Tablet troca a aba
    int openPanelIndex() const;           // -1 = nenhum (no Tablet, a aba atual)
    bool handleBack();                    // fecha o painel aberto; true se fechou algo
    void showZoom(int zoom);              // "800%" por 1 s sobre o canvas

protected:
    void resizeEvent(QResizeEvent* ev) override;
    void showEvent(QShowEvent* ev) override;
    void changeEvent(QEvent* ev) override;

private:
    QToolButton* actionButton(QAction* action, QWidget* parent);
    QToolButton* iconButton(QAction* action, const char* const* art, bool mirrored, QWidget* parent);
    QScrollArea* strip(const char* name, const QList<QAction*>& actions, QBoxLayout** layout);
    void refreshIcons();
    void arrange(TouchLayout layout); // pais e direções do arranjo
    void place();                     // geometria no tamanho atual
    void updateTabs();
    void tabClicked(int index);

    TouchShellParts parts_;
    TouchLayout layout_ = TouchLayout::Portrait;
    int openIndex_ = -1; // painel aberto em Em pé/Deitado
    int tabIndex_ = 0;   // aba atual (Tablet) e último painel escolhido
    bool contextVisible_ = false;

    QWidget* topbar_ = nullptr;
    QLabel* title_ = nullptr;
    QScrollArea* tools_ = nullptr;
    QBoxLayout* toolsLayout_ = nullptr;
    QWidget* paletteArea_ = nullptr;
    QBoxLayout* paletteLayout_ = nullptr;
    QScrollArea* paletteScroll_ = nullptr;
    QWidget* tabs_ = nullptr;
    QList<QToolButton*> tabButtons_;
    QScrollArea* context_ = nullptr;
    QFrame* sheet_ = nullptr;
    QFrame* side_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QLabel* zoom_ = nullptr;
    QTimer* zoomTimer_ = nullptr;
    QList<std::pair<QToolButton*, std::pair<const char* const*, bool>>> iconButtons_;
};
