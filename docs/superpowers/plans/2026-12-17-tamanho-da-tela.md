# Tamanho da tela e Redimensionar sprite — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Imagem › Tamanho da tela… (com âncora 3×3) e Imagem › Redimensionar sprite… (vizinho mais próximo), para todas as camadas e quadros, com Desfazer.

**Architecture:** Operações no núcleo (`CanvasOps`) montam o retrato novo (tamanho + camadas + quadros) e empurram um comando de desfazer que troca os dois retratos pelo novo `Sprite::restoreSized`. O `Document` ganha o sinal `sizeChanged`; canvas, barra de status e opções de ferramenta reagem. Dois diálogos pequenos na UI, com ganchos de teste na MainWindow.

**Tech Stack:** C++20, Qt 6.8 Widgets, Qt Test, CMake/Ninja.

**Spec:** `docs/superpowers/specs/2026-12-17-tamanho-da-tela-design.md`

## Global Constraints

- Tamanhos de 1 a `Sprite::kMaxSize` (2048) em cada lado.
- Soma dos pixels das cels não nulas depois da operação ≤ `Sprite::kMaxProjectPixels`; senão falha sem mudar nada, com mensagem pt-BR.
- Textos da interface em pt-BR; objectNames em inglês.
- Um passo de Desfazer por operação: "Tamanho da tela" e "Redimensionar sprite".
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Diminuir a tela com âncora no centro e tamanhos ímpares: deslocamento negativo truncado, sem pixel fora do lugar.
- Desfazer depois de redimensionar com uma seleção ou conteúdo solto ativo: nada fica fora do sprite.
- Cel vazia continua vazia (o .pxa não cresce à toa).
- Redimensionar para o mesmo tamanho não cria passo de Desfazer.
- Canvas e prévia depois de Desfazer: mostram o tamanho antigo de novo.

---

### Task 1: Núcleo — CanvasOps, Sprite::restoreSized e Document::sizeChanged

**Files:**
- Create: `src/core/CanvasOps.h`, `src/core/CanvasOps.cpp`
- Modify: `src/core/Sprite.h/.cpp`, `src/core/Document.h`, `src/core/CMakeLists.txt`
- Test: `tests/tst_canvasops.cpp`, `tests/CMakeLists.txt` (`artlab_add_test(canvasops)`)

**Interfaces:**
- Produces:
  - `struct CanvasAnchor { int column = 1; int row = 1; };` (0 = esquerda/topo, 1 = centro, 2 = direita/baixo)
  - `QPoint canvasOffset(QSize from, QSize to, CanvasAnchor anchor);`
  - `bool resizeCanvas(Document& doc, QSize size, CanvasAnchor anchor, QString* error = nullptr);`
  - `bool scaleSprite(Document& doc, QSize size, QString* error = nullptr);`
  - `void Sprite::restoreSized(QSize size, SpriteStructure structure);` (cels nulas ou exatamente `size`)
  - `Document::sizeChanged()` (sinal) e `Document::notifySizeChanged()`

- [ ] **Step 1: Testes que falham** — `tst_canvasops.cpp`:
  - `offsetTable`: `canvasOffset({32,32},{48,40},{0,0}) == QPoint(0,0)`; `{1,1}` → `(8,4)`; `{2,2}` → `(16,8)`; `canvasOffset({32,32},{33,33},{1,1}) == (0,0)`; `canvasOffset({32,32},{29,29},{1,1}) == (-1,-1)`; `{2,2}` com 32→29 → `(-3,-3)`.
  - `growKeepsArtAtAnchor`: sprite 4×4, cel (0,0) com pixel vermelho em (0,0); `resizeCanvas(doc,{8,6},{2,2})` → tamanho 8×6, pixel em (4,2), resto transparente; undo → 4×4 e pixel em (0,0); redo → 8×6.
  - `shrinkCrops`: 4×4 com pixel em (3,3); `resizeCanvas(doc,{2,2},{0,0})` → cel 2×2 toda transparente; `{2,2}` âncora → pixel em (1,1).
  - `emptyCelStaysEmpty`: 2 quadros, só o quadro 0 com cel; depois de `resizeCanvas` a cel (0,1) continua `isNull()`.
  - `sameSizeIsNoOp`: `resizeCanvas(doc, doc.sprite().size(), {})` → false, `undoStack().count() == 0`; idem `scaleSprite`.
  - `invalidSizeFails`: `{0,5}` e `{2049,5}` → false, `error` não vazio, nada muda.
  - `tooManyPixelsFails`: sprite 1×1 com 65 quadros, cada um com cel não nula (65 × 2048² > 2²⁸); `resizeCanvas(doc,{2048,2048},{})` → false, erro contém "grande demais", tamanho continua 1×1, nenhum passo de Desfazer.
  - `scaleNearestNeighbour`: 2×2 com cores a, b, c, d; `scaleSprite(doc,{4,4})` → pixel (1,1) == a, (2,0) == b, (0,3) == c, (3,3) == d; `scaleSprite(doc,{2,2})` de volta → as quatro cores no lugar.
  - `operationsClearSelectionAndSignal`: seleção (0,0,2,2); `QSignalSpy spy(&doc, &Document::sizeChanged)`; `resizeCanvas` → `spy.count()==1`, seleção vazia; undo → `spy.count()==2`, seleção vazia.
  - `undoText`: `undoStack().undoText()` == "Tamanho da tela" e, depois do scale, "Redimensionar sprite".

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev --target tst_canvasops` falha por `CanvasOps.h` inexistente.

- [ ] **Step 3: Implementar.** `restoreSized` troca `size_` e chama `restoreStructure`. As operações chamam `doc.notifyStructureAboutToChange()` antes do retrato, montam o retrato novo, empurram `SizedCommand(before{size, structure}, after{size, structure}, text)`; `apply` faz `restoreSized`, `setSelection(QRect())`, `notifySizeChanged()`, `notifyLayersChanged()`, `notifyFramesChanged()`. Erros: "Tamanho inválido: use de 1 a 2048 px." e "O projeto ficaria grande demais (mais de %1 milhões de pixels)." Escala: `cel.scaled(size, Qt::IgnoreAspectRatio, Qt::FastTransformation)` convertida para ARGB32 se preciso.

- [ ] **Step 4: Rodar e ver passar** — `QT_QPA_PLATFORM=offscreen build/dev/tests/tst_canvasops` → todos PASS; depois a suíte inteira.

- [ ] **Step 5: Commit** — "Core: resize canvas with anchor and scale sprite, undoable".

### Task 2: Diálogos Tamanho da tela e Redimensionar sprite

**Files:**
- Create: `src/ui/CanvasSizeDialog.h/.cpp`, `src/ui/SpriteSizeDialog.h/.cpp`
- Modify: `src/ui/CMakeLists.txt`
- Test: `tests/tst_sizedialogs.cpp` (`artlab_add_test(sizedialogs UI)`)

**Interfaces:**
- Consumes: `CanvasAnchor` (Task 1), `Sprite::kMaxSize`.
- Produces:
  - `CanvasSizeDialog(QSize current, QWidget* parent = nullptr)`; `QSize size() const`; `CanvasAnchor anchor() const`. objectNames: `widthSpin`, `heightSpin`, `anchor-<col>-<row>` (QToolButton checável, exclusivo), `currentSizeLabel`.
  - `SpriteSizeDialog(QSize current, QWidget* parent = nullptr)`; `QSize size() const`. objectNames: `widthSpin`, `heightSpin`, `percentSpin` (1–1000 %), `keepRatio` (QCheckBox, ligado).

- [ ] **Step 1: Testes que falham** — `tst_sizedialogs.cpp`:
  - `canvasDefaults`: `CanvasSizeDialog d({32,16})` → `size()=={32,16}`, `anchor()` = {1,1}, `anchor-1-1` marcado, rótulo contém "32×16".
  - `canvasAnchorClick`: clicar `anchor-2-0` → `anchor()` = {2,0} e só ele marcado; mudar `widthSpin` para 48 → `size()=={48,16}`.
  - `canvasOkText`: botão OK com texto "Aplicar".
  - `spriteDefaults`: `SpriteSizeDialog d({32,16})` → `size()=={32,16}`, `percentSpin` 100, `keepRatio` ligado.
  - `spritePercentScalesBoth`: `percentSpin` = 200 → `size()=={64,32}` e os spins mostram 64 e 32.
  - `spriteRatioKept`: `widthSpin` = 48 → `heightSpin` 24, `percentSpin` 150.
  - `spriteRatioOff`: desligar `keepRatio`, `widthSpin` = 48 → altura continua 16.
  - `spriteClampsToMax`: `SpriteSizeDialog d({2048,1024})`, `percentSpin` = 200 → `size()=={2048,1024}` (a largura chega ao máximo e a proporção segura a altura).

- [ ] **Step 2: Ver falhar** (arquivos inexistentes).

- [ ] **Step 3: Implementar.** Mesma montagem do `NewSpriteDialog` (`touchDialogBody`, `addDialogButtons`, sufixo " px"). Âncora: `QGridLayout` 3×3 de `QToolButton` 28×28 num `QButtonGroup` exclusivo, seta/ponto como texto ("↖ ↑ ↗ ← • → ↙ ↓ ↘"). Proporção: ao mudar um spin com `keepRatio`, recalcular o outro por `qRound(valor × outro_atual / atual)` limitado a 1–2048 e a porcentagem por `qRound(100 × largura / atual)`; guarda contra recursão com `QSignalBlocker`. Com percentagem, a escala efetiva é limitada para nenhum lado passar de 2048.

- [ ] **Step 4: Ver passar**; suíte inteira.

- [ ] **Step 5: Commit** — "UI: canvas size and sprite size dialogs".

### Task 3: Janela — menus, ganchos, canvas e barra de status

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`, `src/ui/CanvasView.h/.cpp`
- Test: `tests/tst_mainwindow.cpp`, `tests/tst_canvasview.cpp`

**Interfaces:**
- Consumes: `resizeCanvas`, `scaleSprite`, `Document::sizeChanged` (Task 1); os diálogos (Task 2).
- Produces:
  - Ganchos `std::function<std::optional<std::pair<QSize, CanvasAnchor>>(QSize current)> askCanvasSize;` e `std::function<std::optional<QSize>(QSize current)> askSpriteSize;`
  - Ações no menu Imagem: "Tamanho da tela…" (objectName `canvas-size`) e "Redimensionar sprite…" (`sprite-size`).

- [ ] **Step 1: Testes que falham**:
  - tst_canvasview `sizeChangeRefitsAndRecomposes`: canvas mostrado 300×300 com doc 16×16; `resizeCanvas(doc,{32,32},{0,0})` → `view().zoom()` igual ao de `ViewTransform::fit(QSize(32,32), canvas size)`; `grab()` sem crash e o composto com 32×32 (pintar um pixel em (31,31) depois e conferir `onPixelsChanged` sem assert).
  - tst_mainwindow `canvasSizeActionResizes`: `askCanvasSize` devolve `{{48,40},{0,0}}`; acionar `canvas-size` → sprite 48×40, `sizeLabel` (procurar `QLabel` com texto "48×40 px") e Desfazer volta a 32×32 com o rótulo "32×32 px".
  - tst_mainwindow `spriteSizeActionScales`: `askSpriteSize` devolve `{64,64}` → 64×64; cancelar (nullopt) não cria passo.
  - tst_mainwindow `canvasSizeErrorShown`: `askCanvasSize` devolve `{{2048,2048},{1,1}}` num sprite com 65 quadros com cel → `errors` com 1 mensagem e tamanho inalterado.
  - tst_mainwindow `sizeActionsInImageMenu`: as duas ações existem no menu "Imagem" com os textos exatos.

- [ ] **Step 2: Ver falhar.**

- [ ] **Step 3: Implementar.** CanvasView: no `sizeChanged`, `finishInteraction()` já aconteceu (structureAboutToChange); zera o composto (`composite_ = QImage(); compositeDirty_ = true; invalidateOnion();`), limpa o hover e chama `zoomToFit()`. MainWindow: ações chamam `canvas_->finishInteraction()`, o gancho, e a operação; erro → `showError`. No `sizeChanged`: `updateSizeLabel` (o código já existente da linha do `sizeLabel_`) e `toolOptionsPanel_->setSpriteSize(...)`. Ganchos padrão abrem os diálogos com `execDialog`.

- [ ] **Step 4: Ver passar**; suíte inteira.

- [ ] **Step 5: Commit** — "Window: Image › Canvas size and Resize sprite".

## Fechamento

- `ctest --preset dev` → 100% verde.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
