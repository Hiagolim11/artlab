# Modo ladrilho — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ver › Modo ladrilho: canvas 3×3 e traços/formas que atravessam as bordas.

**Architecture:** `brushPixels` ganha `wrap` (dobra por módulo em vez de recortar); `StrokeOptions` ganha `wrap`, que `StrokeSession` e `ShapeSession` repassam. O `CanvasView` liga o modo, pinta os 8 vizinhos, dobra o pixel do balde/conta-gotas e da barra de status, e repinta os vizinhos quando pixels mudam. A janela só tem a ação.

**Tech Stack:** C++20, Qt 6.8 Widgets, Qt Test, CMake/Ninja.

**Spec:** `docs/superpowers/specs/2026-12-17-modo-ladrilho-design.md`

## Global Constraints

- Textos pt-BR; objectNames em inglês. Ação "Modo ladrilho", objectName `tile-mode`, no menu Ver, marcável, começa desmarcada.
- Fora do modo ladrilho o comportamento atual não muda.
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Traço que começa num vizinho e cruza duas bordas (canto): pixels nos quatro cantos do sprite.
- Pincel grande (32) num sprite pequeno (8×8): sem travar e sem pixel fora da imagem.
- Desfazer um traço que cruzou a borda: volta tudo, dos dois lados.
- Mudar o tamanho da tela com o modo ligado: os vizinhos acompanham o novo tamanho.
- Balde num vizinho com o modo desligado: nada acontece (como hoje fora do sprite).

---

### Task 1: Dobra no pincel, no traço e nas formas

**Files:** Modify `src/core/Brush.h/.cpp`, `src/core/StrokeSession.h/.cpp`, `src/core/ShapeSession.cpp`; Test `tests/tst_brush.cpp`, `tests/tst_stroke.cpp`, `tests/tst_shapes.cpp`

**Interfaces:**
- Produces: `QPoint wrapPixel(QPoint p, QSize size)` (Brush.h); `brushPixels(centers, brush, symmetry, bounds, bool wrap = false)`; `struct StrokeOptions { BrushOptions brush; SymmetryOptions symmetry; bool wrap = false; }`.

- [ ] **Step 1: Testes que falham.**
  - tst_brush `wrapPixelFolds`: `wrapPixel({-1,8},{8,8}) == {7,0}`, `wrapPixel({17,-9},{8,8}) == {1,7}`, `wrapPixel({3,4},{8,8}) == {3,4}`.
  - tst_brush `brushPixelsWrapsAtCorner`: pincel quadrado 3 em (0,0), 8×8: sem wrap 4 pixels; com wrap contém (7,7), (7,0), (0,7), (1,1) e todos dentro de 8×8 (9 distintos).
  - tst_brush `bigBrushWrapsInsideSmallSprite`: pincel 32 em (3,3), 8×8, wrap → todos os pixels dentro de 8×8 e os 64 distintos presentes.
  - tst_stroke `wrappedStrokeCrossesEdge`: 8×8, wrap; traço (6,2)→(9,2) pinta (6,2),(7,2),(0,2),(1,2) e nada mais; Desfazer limpa os quatro.
  - tst_stroke `wrappedStrokeFromNeighbourCorner`: traço (−1,−1)→(0,0) pinta (7,7) e (0,0).
  - tst_shapes `wrappedLineCrossesEdge`: linha (−2,1)→(1,1), wrap → (6,1),(7,1),(0,1),(1,1).
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: brush, strokes and shapes can wrap around the sprite".

### Task 2: Canvas e janela em modo ladrilho

**Files:** Modify `src/ui/CanvasView.h/.cpp`, `src/ui/MainWindow.cpp`; Test `tests/tst_canvasview.cpp`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: `wrapPixel`, `StrokeOptions::wrap`.
- Produces: `CanvasView::setTiled(bool)`, `bool isTiled() const`.

- [ ] **Step 1: Testes que falham.**
  - tst_canvasview `tiledDrawsNeighbours`: sprite com um pixel vermelho em (0,0), `setTiled(true)`, zoom fixo; a captura do widget no centro do pixel (L,0) (vizinho da direita) e (0,−A)... é vermelha; com `setTiled(false)` não é.
  - tst_canvasview `tiledStrokeFromNeighbourWraps`: Lápis, clique no pixel (−1,0) → pixel (L−1,0) pintado.
  - tst_canvasview `tiledPickAndFillUseWrappedPixel`: conta-gotas em (L,0) pega a cor de (0,0); balde em (−1,−1) pinta a região de (L−1,A−1).
  - tst_canvasview `tiledHoverReportsWrappedPixel`: mover para o pixel (L+2, 1) emite `hoverPixelChanged((2,1), true)`.
  - tst_canvasview `tiledOffDiscardsOutside`: com o modo desligado, clique em (−1,0) não pinta nada.
  - tst_mainwindow `tileModeActionTogglesCanvas`: ação `tile-mode` no menu Ver, marcável, desmarcada; `trigger()` → `canvas()->isTiled()`.
- [ ] **Step 2–5:** ver falhar; implementar (pintar 8 vizinhos com xadrez + composto; fundo/efeitos fora da área 3×3; `onPixelsChanged` repinta as 9 cópias; selecionar e mover inalterados); ver passar + suíte; commit "Canvas: tile mode with a 3×3 view".

## Fechamento

- `ctest --preset dev` verde; captura do canvas com o modo ligado.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
