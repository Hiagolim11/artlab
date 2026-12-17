# Sombreamento e pontilhado — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Tinta do Lápis: Normal, Sombrear (anda na paleta) e Pontilhado (xadrez).

**Architecture:** `Ink.h` com o enum e as funções puras; `StrokeOptions` ganha `ink` e `shadeStep`, e o `StrokeSession` decide a cor de cada pixel. O painel Pincel ganha o combo; o canvas passa a tinta só para o Lápis, com o sentido pelo botão.

**Tech Stack:** C++20, Qt 6.8 Widgets, Qt Test, CMake/Ninja.

**Spec:** `docs/superpowers/specs/2026-12-17-sombreamento-pontilhado-design.md`

## Global Constraints

- Textos pt-BR; objectNames em inglês. Linha "Tinta", combo `inkCombo` com "Normal", "Sombrear", "Pontilhado" nessa ordem.
- Clique esquerdo = uma cor para a esquerda (índice − 1); direito = para a direita (índice + 1).
- Desfazer: "Sombrear" para o sombreamento; "Pintar" continua para Normal e Pontilhado.
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Paleta com a mesma cor duas vezes: usa a primeira ocorrência, sem pular.
- Sombrear numa cel vazia (sem cel): não cria cel nem passo de Desfazer.
- Sombrear com pixel-perfect ligado: o canto desfeito volta à cor de antes do traço.
- Pontilhado com espelho: as cópias espelhadas também seguem o xadrez da imagem.
- Borracha com tinta Sombrear escolhida: apaga normalmente.

---

### Task 1: Tinta no traço

**Files:** Create `src/core/Ink.h/.cpp`, `tests/tst_ink.cpp`; Modify `src/core/StrokeSession.h/.cpp`, `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_stroke.cpp`

**Interfaces:**
- Produces: `enum class Ink { Normal, Shade, Dither };`; `std::optional<QRgb> shadeColor(QRgb pixel, const QList<QRgb>& palette, int step);` (nullopt: transparente ou fora da paleta; senão a cor no índice limitado às pontas); `bool ditherHit(QPoint p);` ((x + y) par); `StrokeOptions::ink` (`Ink::Normal`) e `StrokeOptions::shadeStep` (`-1`).

- [ ] **Step 1: Testes que falham.**
  - tst_ink `shadeMovesAlongPalette`: paleta [A,B,C]: B,−1 → A; B,+1 → C; A,−1 → A; C,+1 → C.
  - tst_ink `shadeIgnoresUnknownAndTransparent`: cor fora → nullopt; `0` → nullopt.
  - tst_ink `shadeUsesFirstOccurrence`: paleta [A,B,A,C]: A,+1 → B.
  - tst_ink `ditherIsCheckerboard`: (0,0) sim, (1,0) não, (1,1) sim, (0,3) não.
  - tst_stroke `shadeStrokeShiftsOncePerStroke`: paleta [A,B,C]; (0,0)=B, (1,0)=B, (2,0)=X (fora), (3,0) transparente; traço Sombrear passo −1 de (0,0)→(3,0)→(0,0): (0,0)=A, (1,0)=A, (2,0)=X, (3,0)=0; `undoText()` "Sombrear"; Desfazer volta B,B.
  - tst_stroke `shadeOnEmptyCelDoesNothing`: sem cel → `finish()` false, cel nula, pilha vazia.
  - tst_stroke `ditherStrokePaintsCheckerboard`: traço (0,0)→(3,0) Pontilhado: (0,0),(2,0) pintados; (1,0),(3,0) não.
  - tst_stroke `ditherFollowsImageWithMirror`: espelho ↔ em 8×8, ponto (1,1): (1,1) e (6,1)? (6+1 ímpar → não) — só (1,1) pintado.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: shading and dither inks for strokes".

### Task 2: Painel Pincel e canvas

**Files:** Modify `src/ui/ToolOptions.h`, `src/ui/ToolOptionsPanel.h/.cpp`, `src/ui/CanvasView.cpp`; Test `tests/tst_tooloptionspanel.cpp`, `tests/tst_canvasview.cpp`

**Interfaces:**
- Consumes: `Ink`, `StrokeOptions::ink/shadeStep`.
- Produces: `ToolOptions::ink` (`Ink::Normal`); combo `inkCombo`.

- [ ] **Step 1: Testes que falham.**
  - tst_tooloptionspanel `inkComboRoundTrip`: 3 itens com os textos; escolher índice 1 → `optionsChanged` com `ink == Ink::Shade`; `setOptions` com `Dither` → índice 2.
  - tst_canvasview `pencilShadeUsesButtonDirection`: paleta [A,B,C], B em (2,2) e (4,4), tinta Sombrear: clique esquerdo em (2,2) → A; direito em (4,4) → C.
  - tst_canvasview `pencilDitherPaintsCheckerboard`: arrastar (0,0)→(3,0) → só (0,0) e (2,0).
  - tst_canvasview `eraserAndShapesIgnoreInk`: tinta Sombrear; borracha num pixel B apaga; Linha de (0,5) a (3,5) pinta os 4.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Brush panel: pencil ink (normal, shading, dither)".

## Fechamento

- `ctest --preset dev` verde; captura do painel Pincel com a linha Tinta.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
