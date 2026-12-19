# Degradê com pontilhado Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** ferramenta Degradê linear/radial com pontilhado Bayer ou suave.

**Architecture:** núcleo em `src/core/Gradient.h/.cpp` (cálculo + GradientSession no molde da ShapeSession); a ferramenta
no CanvasView, opções no ToolOptions/ToolOptionsPanel, ícone no gerador de temas.

**Tech Stack:** C++20, Qt 6 Widgets, QtTest, Python/PIL (ícones).

**Spec:** `docs/superpowers/specs/2026-12-19-degrade-pontilhado-design.md`

## Global Constraints
- Atalho Shift+G; texto do passo "Degradê"; pontilhado padrão 4×4; forma padrão Linear.
- `Tool::Gradient` entra no fim do enum (a ordem dos ícones segue o enum).

## Review Focus
- Cel nula (camada vazia): a área é a cel inteira; cancelar deixa a cel nula de novo (Task 1).
- Seleção ativa limita o degradê mesmo com a área da cor maior (Task 1).
- Início fora do sprite ou camada travada/oculta/referência não faz nada (Task 1/2).
- Modo ladrilho: o clique é dobrado para dentro do sprite como no Balde (Task 2).
- Botão direito inverte as cores (Task 2).

---

### Task 1: Degradê no núcleo

**Files:** Create `src/core/Gradient.h/.cpp`, `tests/tst_gradient.cpp`; Modify `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `enum class GradientShape { Linear, Radial };` `enum class GradientDither { Smooth, Bayer2, Bayer4, Bayer8 };`
  - `struct GradientOptions { GradientShape shape = Linear; GradientDither dither = Bayer4; bool contiguous = true; int tolerance = 0; bool operator== = default; };`
  - `double gradientPosition(QPoint pixel, QPoint from, QPoint to, GradientShape shape);` (0–1; from == to → 0)
  - `QRgb gradientColor(double position, QPoint pixel, QRgb a, QRgb b, GradientDither dither);`
  - `class GradientSession` — `GradientSession(Document&, int layer, int frame, QPoint start, QRgb a, QRgb b, const GradientOptions&)`;
    `bool isActive() const`; `void update(QPoint end, bool constrain)`; `bool commit()`; `void cancel()`; destrutor cancela.

- [ ] **Step 1: Testes que falham** (tst_gradient)
  - `linearPositions`: de (0,0) a (4,0): (0,0)→0, (4,0)→1, (2,0)→0.5, (2,5)→0.5, (-3,0)→0; from == to → 0.
  - `radialPositions`: de (2,2) a (6,2): (2,6)→1, (4,2)→0.5, (9,9)→1.
  - `bayerLevels`: Bayer2 com posição 0.5 no bloco 2×2 → 2 pixels da cor b; Bayer4 com 0.25 no bloco 4×4 → 4; posição 0 → nenhum;
    1 → todos; Smooth 0.5 entre preto e branco → qRgba(128,128,128,255).
  - `sessionFillsColorArea`: sprite 8×4, x<4 vermelho, resto vazio; início (5,0), fim (7,0), Bayer4, preto→branco:
    x<4 continua vermelho; (5,y) preto; (7,y) branco; commit → 1 passo "Degradê"; desfazer volta.
  - `sessionEmptyCelFillsAll`: camada vazia 4×4, início (0,0) fim (3,0) → os 16 pixels pintados; `cancel()` → cel nula.
  - `sessionRespectsSelection`: seleção (0,0,2,4) → pixels x≥2 continuam vazios.
  - `clickWithoutDragDoesNothing`: update(início) → commit false, nenhum passo.
  - `inactiveCases`: camada travada, início fora do sprite → `isActive()` falso.
- [ ] **Step 2–5:** ver falhar; implementar (reusar `fillMask` do Balde, `regionMask` da seleção, `constrainLineEnd`);
  ver passar + suíte; commit "Core: gradient fill with ordered dithering".

### Task 2: Ferramenta na janela

**Files:** Modify `src/ui/ToolOptions.h`, `src/ui/ToolOptionsPanel.h/.cpp`, `src/ui/CanvasView.h/.cpp`, `src/ui/Theme.cpp`,
`src/ui/MainWindow.cpp`, `tools/gen_theme_assets.py`, `resources/themes/*/icons/gradient.png`, `README.md`, tests
`tst_canvasview`, `tst_tooloptionspanel` (ou onde o painel é testado), `tst_mainwindow`, `tst_themeassets`.

**Interfaces:** Consumes Task 1. Produces `Tool::Gradient`, `ToolOptions::gradientShape/gradientDither`, combos
`gradientShapeCombo` ("Linear", "Radial") e `gradientDitherCombo` ("Suave", "2×2", "4×4", "8×8").

- [ ] **Step 1: Testes que falham**
  - tst_canvasview `gradientDragPaints`: Tool::Gradient, arrasto de (0,0) a (7,0) numa camada vazia → (0,0) primária,
    (7,0) secundária, 1 passo; com botão direito, (0,0) secundária; Esc no meio do arrasto → cel vazia, nenhum passo.
  - painel: combos com os itens e valores padrão; mudar vai para `options()`.
  - tst_mainwindow: ferramenta "Degradê" depois de "Balde" na barra, atalho Shift+G.
  - tst_themeassets: ícone gradient nos dois temas (a lista de chaves cresce).
- [ ] **Step 2–5:** ver falhar; implementar; gerar ícones (`python3 tools/gen_theme_assets.py resources/themes` e `--check`);
  ver passar + suíte; captura; commit "Window: gradient tool"; README seção "Degradê".

## Fechamento
- `ctest --preset dev` verde.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
