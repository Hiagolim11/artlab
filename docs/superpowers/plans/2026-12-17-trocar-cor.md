# Trocar cor — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Imagem › Trocar cor…: troca uma cor por outra, com tolerância, na cel, na camada inteira ou no sprite todo, dentro da seleção.

**Architecture:** `ColorReplace.h` com `ColorReplaceOptions`, `colorMatches()` e `replaceColorIn()` (puras); `replaceColor()` em `RegionOps` monta um passo composto com um `PaintCommand` por cel alterada. `ReplaceColorDialog` pergunta as opções; a janela tem a ação, o gancho `askReplaceColor` e a mensagem na barra de status.

**Tech Stack:** C++20, Qt 6.8 Widgets, Qt Test, CMake/Ninja.

**Spec:** `docs/superpowers/specs/2026-12-17-trocar-cor-design.md`

## Global Constraints

- Textos pt-BR; objectNames em inglês. Ação "Trocar cor…" (`replace-color`, Shift+R) no menu Imagem, logo depois de "Contorno…".
- Desfazer: "Trocar cor" (um passo só).
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Seleção passando da borda do sprite: a área é recortada ao sprite.
- "De" transparente com RGB diferente de zero: bate com todo pixel de alfa 0.
- Camada oculta ou travada no escopo "todo o sprite": pulada, sem falhar.
- Nada a trocar: nenhum passo de Desfazer e a mensagem "Nenhum pixel com essa cor."
- "De" igual a "Para": nada muda, sem passo.

---

### Task 1: Regra e operação

**Files:** Create `src/core/ColorReplace.h/.cpp`, `tests/tst_colorreplace.cpp`; Modify `src/core/RegionOps.h/.cpp`, `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `enum class ReplaceScope { Cel, Layer, Sprite };`
  - `struct ColorReplaceOptions { QRgb from = qRgba(0,0,0,255); QRgb to = qRgba(255,255,255,255); int tolerance = 0; ReplaceScope scope = ReplaceScope::Cel; bool operator==(const ColorReplaceOptions&) const = default; };`
  - `bool colorMatches(QRgb pixel, QRgb from, int tolerance);`
  - `int replaceColorIn(QImage& img, const QRect& area, QRgb from, QRgb to, int tolerance);` → pixels que mudaram de valor.
  - `int replaceColor(Document& doc, int layer, int frame, const ColorReplaceOptions& o);` (RegionOps) → pixels trocados; um passo "Trocar cor" se > 0.

- [ ] **Step 1: Testes que falham** (tst_colorreplace; R = vermelho, B = azul):
  - `exactMatchOnly`: tolerância 0; qRgba(254,0,0,255) não bate com R; R bate.
  - `toleranceUsesLargestChannelDifference`: qRgba(250,5,0,255) bate com R na tolerância 5, não na 4.
  - `transparentMatchesAnyAlphaZero`: pixel qRgba(9,9,9,0) bate com "De" qRgba(0,0,0,0) e com qRgba(50,0,0,0).
  - `replaceCountsAndLimitsToArea`: imagem 4×1 toda R, área (1,0,2,1) → 2; só x=1,2 viram B.
  - `replaceToTransparentIsPureZero`: "Para" qRgba(10,20,30,0) → pixel = 0.
  - `celScopeIsOneUndoStep`: Document 4×4, cel com 3 pixels R → `replaceColor` = 3, `undoText()` "Trocar cor", Desfazer volta a R.
  - `layerScopeChangesAllFramesInOneStep`: 3 quadros, R em cada → escopo Layer = 3, pilha com 1 passo, Desfazer volta os três.
  - `spriteScopeSkipsHiddenAndLocked`: 3 camadas (uma oculta, uma travada), R em todas → só a editável muda.
  - `selectionLimitsArea`: seleção (0,0,2,2) maior que nada, R em (0,0) e (3,3) → só (0,0) troca; seleção (2,2,10,10) recortada ao sprite sem falhar.
  - `nothingToReplaceMakesNoStep`: sem R na cel → 0 e pilha vazia; "De" == "Para" → 0.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: replace color rule and operation".

### Task 2: Diálogo e janela

**Files:** Create `src/ui/ReplaceColorDialog.h/.cpp`, `tests/tst_replacecolordialog.cpp`; Modify `src/ui/MainWindow.h/.cpp`, `src/ui/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_mainwindow.cpp`, `README.md`

**Interfaces:**
- Consumes: `ColorReplaceOptions`, `replaceColor`.
- Produces: `ReplaceColorDialog(QRgb from, QRgb to, QWidget* parent = nullptr)`; `ColorReplaceOptions options() const`; objectNames `replaceFrom`, `replaceTo` (QPushButton), `replaceTolerance` (QSpinBox 0–255), `replaceScope` (QComboBox: "Nesta cel", "Em todos os quadros da camada", "Em todo o sprite"); MainWindow gancho `std::function<std::optional<ColorReplaceOptions>(QRgb from, QRgb to)> askReplaceColor;`.

- [ ] **Step 1: Testes que falham.**
  - tst_replacecolordialog `defaults`: título "Trocar cor"; `options()` = {from, to, 0, Cel}; textos do combo; botão OK "Aplicar".
  - tst_replacecolordialog `resultCarriesChoices`: tolerância 12 + escopo índice 2 → tolerance 12, Sprite.
  - tst_mainwindow `replaceColorActionRecolors`: ação `replace-color` no menu Imagem, Shift+R; gancho recebe (principal, secundária); devolve {R→B, Layer} com R em 2 quadros → ambos B, um passo, status "2 pixels trocados"; sem R → status "Nenhum pixel com essa cor."; gancho cancelado → sem passo.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Window: Imagem > Trocar cor dialog"; README: linha em "Imagem".

## Fechamento

- `ctest --preset dev` verde.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
