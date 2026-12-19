# Pincel personalizado Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ctrl+B transforma a seleção num pincel que o Lápis, a Borracha e as formas carimbam.

**Architecture:** `BrushOptions` ganha a forma `Custom` com a imagem; `brushDabs` devolve pixel e cor por ponto e é
usado por `StrokeSession` e `ShapeSession`; o painel Pincel oferece a ponta e a opção de cor; a janela cria o pincel.

**Tech Stack:** C++20, Qt 6 Widgets, Qt Test.

**Spec:** docs/superpowers/specs/2026-12-19-pincel-personalizado-design.md

## Global Constraints
- Máximo 64×64 depois de cortar as bordas transparentes (`kMaxCustomBrushSide = 64`).
- Textos: "Novo pincel da seleção" (Ctrl+B), "Personalizada", "Pintar com a cor principal",
  "Pincel personalizado: %1×%2 px", "Selecione a área do pincel primeiro.", "A seleção está vazia.",
  "O pincel pode ter no máximo 64×64 px.".
- Âncora −(L−1)/2…L/2, como `brushFootprint`.

## Review Focus
- Pincel com pixels semitransparentes: pintam com a cor deles, como o Lápis faz hoje (Task 1).
- Borracha com pincel personalizado: apaga só o formato opaco (Task 1).
- Escolher "Quadrada" depois de criar o pincel: volta ao normal e "Personalizada" continua disponível (Task 2).
- Seleção que só pega pixels transparentes: status, nada muda (Task 2).
- Simetria com pincel colorido: as cópias espelham também o desenho (Task 1).

---

### Task 1: Núcleo — ponta personalizada e carimbo

**Files:**
- Modify: `src/core/Brush.h/.cpp`, `src/core/StrokeSession.cpp`, `src/core/ShapeSession.cpp`
- Test: `tests/tst_brush.cpp`, `tests/tst_stroke.cpp`, `tests/tst_shapes.cpp`

**Interfaces:**
- Produces: `enum class BrushShape { Square, Round, Custom };`
  `BrushOptions::image` (QImage ARGB32) e `BrushOptions::imageUsesColor` (bool, padrão false);
  `constexpr int kMaxCustomBrushSide = 64;`
  `QList<QPoint> brushFootprint(const BrushOptions& brush);` (Custom: pixels com alfa > 0; sem imagem = Quadrada)
  `struct BrushDab { QPoint pixel; QRgb color; };`
  `QList<BrushDab> brushDabs(const QList<QPoint>& centers, const BrushOptions& brush, const SymmetryOptions& symmetry, QSize bounds, bool wrap, QRgb color);`
  `QImage customBrushImage(const QImage& content, QString* error);` (corta bordas; nulo + erro se vazio ou grande)

- [ ] Testes tst_brush: `customFootprintSkipsTransparent`, `customAnchorsLikeSquare` (3×2 → x −1…1, y 0…1),
  `customWithoutImageIsSquare`, `dabsUseImageColors` (e `imageUsesColor` → todos na cor dada), `dabsMirrorImage`
  (simetria horizontal: a cópia tem as cores espelhadas), `customBrushImageTrimsAndLimits` (bordas cortadas;
  vazio → "A seleção está vazia."; 65×10 → "O pincel pode ter no máximo 64×64 px.").
- [ ] Testes tst_stroke: `customBrushStampsColors` (um ponto carimba as cores; traço é um passo de desfazer),
  `customBrushErasesShape` (borracha apaga só onde o pincel é opaco). tst_shapes: `lineStampsCustomBrush`.
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "Core: custom brush tip".

### Task 2: Painel, cursor e menu

**Files:**
- Modify: `src/ui/ToolOptionsPanel.h/.cpp`, `src/ui/CanvasView.cpp`, `src/ui/MainWindow.h/.cpp`, `README.md`
- Test: `tests/tst_tooloptionspanel.cpp`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: Task 1.
- Produces: item 2 "Personalizada" no `tipCombo` (desativado sem imagem); `brushColorCheck` ("Pintar com a cor
  principal", só ativo com a ponta personalizada); `sizeSpin` desativado com ela. Ação `brush-from-selection`.

- [ ] Testes tst_tooloptionspanel `customTipNeedsImage` (sem imagem o item está desativado; `setOptions` com imagem e
  Custom → item ativo e escolhido, tamanho desativado, `brushColorCheck` ativo; escolher Quadrada mantém a imagem em
  `options()`). tst_mainwindow `brushFromSelection` (sem seleção → status e nada muda; seleção transparente → status;
  com pixels → ferramenta Lápis, ponta Custom com a imagem cortada, status "Pincel personalizado: L×A px"; um clique
  no canvas carimba).
- [ ] Implementar; README "### Pincel personalizado". Commit "Window: brush from selection".

## Fechamento
- `ctest --preset dev` verde; revisão final (self-review); merge `--no-ff` no `main`.
