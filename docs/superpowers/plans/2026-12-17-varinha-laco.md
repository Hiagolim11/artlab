# Varinha mágica e laço — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Seleção de qualquer formato (QRegion), ferramentas Varinha mágica (W) e Laço (Q), Shift soma / Alt tira, e Editar › Inverter seleção.

**Architecture:** `Document::selection()` passa a ser `QRegion`; `SelectionShapes.h` concentra as contas de região (máscara ↔ região, região da varinha, do laço, combinar). `RegionOps` e `FloatingSelection` usam a região para mascarar os pixels. `CanvasView` ganha as duas ferramentas, os modificadores e desenha o contorno com `QPainterPath::addRegion`. A janela põe as ferramentas na barra (ícones do gerador de tema) e a ação Inverter.

**Tech Stack:** C++20, Qt 6.8 Widgets, Qt Test, CMake/Ninja, Python 3 + Pillow (gerador de ícones).

**Spec:** `docs/superpowers/specs/2026-12-17-varinha-laco-design.md`

## Global Constraints

- Textos pt-BR; objectNames em inglês.
- Ferramentas: "Varinha mágica" (W, dica "Varinha mágica (W) — Shift soma, Alt tira"), "Laço" (Q, dica "Laço (Q) — Shift soma, Alt tira"); a dica da Seleção vira "Seleção retangular (M) — Shift soma, Alt tira". Ordem na barra: … Seleção, Varinha mágica, Laço, Mover, Conta-gotas.
- `enum class Tool` ganha `MagicWand, Lasso` no fim (o índice escolhe o ícone em `toolIconKeys()`: "wand", "lasso").
- "Inverter seleção" (`invert-selection`, Ctrl+Shift+I) no menu Editar, logo depois de "Desmarcar".
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Mover uma seleção de formato livre até passar da borda e voltar: a seleção volta inteira (é recalculada a partir da original, não da recortada).
- Varinha em cel vazia: seleciona tudo (tudo é transparente); em camada oculta: também funciona (só lê).
- Laço com um ponto só (clique): desmarca; laço que sai do sprite: recortado.
- Alt com a ferramenta de seleção não vira conta-gotas (o conta-gotas com Alt é só das de desenho).
- Seleção vazia depois de Alt tirar tudo: equivale a nenhuma seleção.

---

### Task 1: Seleção como região

**Files:** Create `src/core/SelectionShapes.h/.cpp`, `tests/tst_selectionshapes.cpp`; Modify `src/core/Document.h/.cpp`, `src/core/SelectionCommand.h/.cpp`, `src/core/RegionOps.h/.cpp`, `src/core/FloatingSelection.h/.cpp`, `src/core/CMakeLists.txt`, `src/ui/CanvasView.h/.cpp` (tipos), `src/ui/MainWindow.cpp` (tipos), `tests/tst_selection.cpp`, `tests/tst_canvasview.cpp`, `tests/tst_mainwindow.cpp` (comparações com `QRegion`), `tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `QRegion Document::selection() const; void setSelection(const QRegion&); signal selectionChanged(const QRegion&)` (recorta ao sprite).
  - `SelectionCommand(Document*, QRegion before, QRegion after, QUndoCommand* parent = nullptr)`.
  - `QImage regionMask(const QRegion& region, const QRect& bounds);` (Grayscale8 do tamanho de bounds, 255 = dentro)
  - `QRegion maskRegion(const QImage& mask, QPoint topLeft);` (pixel ≠ 0 entra; monta por faixas com `setRects`)
  - `QImage maskedCopy(const QImage& img, const QRegion& region);` (o retângulo envolvente, fora da região transparente)
  - `pushRegionEdit(..., const QRegion& selectionBefore, const QRegion& selectionAfter, ...)`.

- [ ] **Step 1: Testes que falham.**
  - tst_selectionshapes `maskRoundTrip`: região em L (duas faixas) → `regionMask` → `maskRegion` devolve a mesma região; 2048×2048 cheio vira 1 retângulo de área total.
  - tst_selectionshapes `maskedCopyClearsOutside`: imagem 3×3 opaca, região em L → cópia 3×3 com os pixels fora do L em 0.
  - tst_selection `nonRectSelectionClipsToSprite`: `setSelection(QRegion(-2,-2,4,4) + QRect(10,10,9,9))` num 16×16 → `QRegion(0,0,2,2) + QRegion(10,10,6,6)`.
  - tst_selection `deleteOnlyInsideShape`: L selecionado num quadrado opaco → só o L fica transparente.
  - tst_selection `copyShapeIsTransparentOutside`: `copySelection` com L → tamanho do retângulo envolvente, canto fora do L = 0.
  - tst_selection `flipShapeMovesPixelsAndSelection`: L em (0,0)-(2,2) com cores por pixel → espelhar horizontal: pixels do L espelhados no retângulo envolvente, seleção espelhada, pixel fora do L igual.
  - tst_selection `rotateShapeRotatesSelection`: L 3×2 → girar horário: seleção = L girado; pixels fora do formato (no retângulo antigo) iguais.
  - tst_selection `liftShapeMovesOnlyShape`: L levantado e movido +3,0 → origem do L transparente, pixel fora do L igual, seleção = L deslocado; mover para (−20,0) e voltar → seleção volta inteira.
  - tst_outline `outlineRespectsShape`: seleção em L e pixel no canto do L → contorno não pinta fora do L.
  - tst_colorreplace `replaceRespectsShape`: L selecionado → só pixels do L trocados.
  - (comparações existentes com `QRect` passam a `QRegion(QRect(...))`.)
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: selection is a region (any shape)".

### Task 2: Regiões da varinha e do laço

**Files:** Modify `src/core/SelectionShapes.h/.cpp`, `src/core/FloodFill.h/.cpp`, `tests/tst_selectionshapes.cpp`

**Interfaces:**
- Produces:
  - `std::vector<uint8_t> fillMask(const QImage& image, QPoint seed, int tolerancePercent, bool contiguous);` (FloodFill.h; w×h, 1 = combina; `floodFill` passa a usá-la)
  - `QRegion wandRegion(const QImage& cel, QSize spriteSize, QPoint seed, int tolerancePercent, bool contiguous);` (cel nula = transparente; seed fora → região vazia)
  - `QRegion lassoRegion(const QVector<QPoint>& points, QSize spriteSize);` (centro dentro pela regra não-zero + pixels da linha; recortado; < 2 pontos distintos → só os pixels da linha)
  - `enum class SelectionMode { Replace, Add, Subtract };` `QRegion combineSelection(const QRegion& current, const QRegion& shape, SelectionMode mode);`

- [ ] **Step 1: Testes que falham** (tst_selectionshapes):
  - `wandContiguousStopsAtOtherColor`: 5×1 R R B R R, semente 0 → {0,1}; global → {0,1,3,4}.
  - `wandToleranceAndEmptyCel`: cel nula 4×4 → região do sprite inteiro; semente fora → vazia; tolerância 2% aceita (250,5,0).
  - `lassoFillsInsideByCenters`: quadrado (1,1)-(6,1)-(6,6)-(1,6) → contém (3,3) e a borda; não contém (0,0) nem (7,7).
  - `lassoSelfCrossingIsFilled`: "8" deitado (laço que se cruza) → os dois lóbulos dentro.
  - `lassoClipsToSprite`: pontos fora do sprite → região recortada, sem falhar.
  - `combineModes`: Replace devolve a forma; Add une; Subtract tira.
  - tst_fill continua verde (floodFill usando fillMask).
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: magic wand and lasso regions".

### Task 3: Ferramentas no canvas

**Files:** Modify `src/ui/CanvasView.h/.cpp`, `tests/tst_canvasview.cpp`

**Interfaces:**
- Consumes: `wandRegion`, `lassoRegion`, `combineSelection`, `SelectionMode`.
- Produces: `Tool::MagicWand`, `Tool::Lasso`; `QVector<QPoint> CanvasView::lassoPreview() const` (pontos do laço em andamento, vazio fora do arrasto).

- [ ] **Step 1: Testes que falham** (tst_canvasview, com o helper de clique/arrasto existente):
  - `wandClickSelectsColor`: cel com bloco R 2×2 em (1,1) num fundo transparente; Varinha clica (1,1) → seleção = o bloco.
  - `wandShiftAddsAltSubtracts`: dois blocos R separados; clique no primeiro, Shift+clique no segundo → os dois; Alt+clique no primeiro → só o segundo.
  - `lassoDragSelectsInside`: arrasto (1,1)→(8,1)→(8,8)→(1,8) → seleção contém (4,4); durante o arrasto `lassoPreview()` não vazio; depois vazio.
  - `lassoClickDeselects`: clique sem arrastar → seleção vazia.
  - `rectSelectShiftAdds`: retângulo, Shift+outro retângulo → união; Alt na Seleção não pega cor (cor principal igual).
  - `selectionOutlineFollowsShape`: seleção em L → o canvas pinta tracejado num pixel da quina interna do L (captura com `grab()`), e não no canto que ficou de fora.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Canvas: magic wand and lasso tools".

### Task 4: Janela, ícones e Inverter seleção

**Files:** Modify `tools/gen_theme_assets.py`, `resources/themes/*/icons/` (wand, lasso), `src/ui/Theme.cpp`, `src/ui/MainWindow.h/.cpp`, `tests/tst_mainwindow.cpp`, `tests/tst_themeassets.cpp`, `README.md`

**Interfaces:**
- Consumes: `Tool::MagicWand`, `Tool::Lasso`.
- Produces: `toolIconKeys()` com "wand" e "lasso" no fim; ação `invert-selection`.

- [ ] **Step 1: Testes que falham.**
  - tst_themeassets: os ícones "wand" e "lasso" (e @2x) existem nos dois temas.
  - tst_mainwindow `selectionToolsInToolbar`: as ações "Varinha mágica" (W) e "Laço" (Q) existem, vêm logo depois de "Seleção" e trocam a ferramenta do canvas; têm ícone.
  - tst_mainwindow `invertSelection`: seleção (0,0,4,4) num 32×32 → Inverter → não contém (0,0), contém (10,10); sem seleção → tudo; Inverter de tudo → vazia.
  - menusHaveExactTexts: Editar ganha "Inverter seleção" depois de "Desmarcar".
- [ ] **Step 2–5:** ver falhar; desenhar os ícones no gerador e rodá-lo; implementar; ver passar + suíte; commit "Window: magic wand, lasso and invert selection"; README: seção "Seleção".

## Fechamento

- `ctest --preset dev` verde; captura do canvas com uma seleção de laço.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
