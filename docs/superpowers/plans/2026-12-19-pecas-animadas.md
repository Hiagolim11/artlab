# Peças animadas no tilemap Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Peças do tileset com 2–16 quadros que seguem a linha do tempo (quadro f mostra `f mod N`), pintadas no mapa, salvas no `.pxa` e exportadas animadas para o Godot 4.

**Architecture:** `Tileset` ganha os quadros extras de cada peça; o `Sprite` renderiza a camada de tilemap por quadro (imagens divididas entre quadros da mesma fase); `Document::syncTilemap` passa a gravar no quadro da peça do quadro pintado. `TilemapOps` ganha animar/parar; o `.pxa` grava uma segunda folha; a exportação Godot põe os quadros em "planos" à direita e escreve as chaves de animação no `.tres`.

**Tech Stack:** C++20, Qt 6 Widgets, QtTest, CMake presets.

**Spec:** `docs/superpowers/specs/2026-12-19-pecas-animadas-design.md`

## Global Constraints

- Textos de interface em pt-BR; linhas com até ~120 colunas; comentários em pt-BR.
- Quadro da peça no quadro f da linha do tempo: `f mod N`; 1 ≤ N ≤ 16 (`kMaxTileFrames = 16`).
- Sem peça animada, nada muda: uma imagem só por camada de tilemap, `.pxa` sem chaves novas, exportação igual.
- Toda mudança de tileset/quadros é um passo de desfazer (estrutura); textos "Animar peça", "Animar terreno", "Parar animação".
- Godot: quadros em `base + (1 + animation_separation.x) × k` com `animation_columns = 0`; `.tres` escreve `x:y/animation_separation = Vector2i(W - 1, 0)` e `x:y/animation_frame_k/duration = <s>` antes de `x:y/0 = 0`; duração do quadro k = duração do quadro `k mod F` da linha do tempo em segundos.
- Testes: `export QT_ROOT=$HOME/Qt/6.8.3/gcc_64; ctest --preset dev` (79 hoje, todos verdes).

## Review Focus

- Desfazer "Animar peça" que criou quadros com o quadro atual entre os criados: canvas e timeline voltam a um quadro válido, sem travar.
- Apagar quadros da linha do tempo até F < N e pintar: não trava; os quadros da peça além de F continuam guardados.
- `.pxa` com contagem de quadros mas sem a folha extra (ou folha de tamanho errado): abre com as peças paradas.
- Exportação Godot com peça animada de terreno, peça solta animada e camada oculta juntas: toda célula de quadro cabe na folha.
- Paleta ligada com peça animada (F ≥ N): a cor muda em todos os quadros da peça.

---

### Task 1: Quadros no tileset e camada renderizada por quadro

**Files:**
- Modify: `src/core/Tilemap.h/.cpp`, `src/core/Sprite.h/.cpp`
- Test: `tests/tst_tilemap.cpp`

**Interfaces:**
- Produces (Tilemap.h):
  - `constexpr int kMaxTileFrames = 16;`
  - `Tileset::extraFrames` (`std::vector<std::vector<QImage>>`): vazio (nenhuma peça anima) ou um item por peça com os quadros 1…N−1.
  - `int tileFrameCount(const Tileset&, int tile)` (1 para peça inválida ou parada).
  - `const QImage& tileFrameImage(const Tileset&, int tile, int frame)` — quadro `frame mod N`; imagem nula para peça inválida.
  - `QImage* tileFrameImageRef(Tileset&, int tile, int frame)` — o mesmo, editável; nullptr se inválida.
  - `qint64 tilesetCycle(const Tileset&)` — mmc das contagens das peças (1 sem animação; no máximo 720720).
  - `QImage renderTilemap(const TilemapGrid&, const Tileset&, QSize sprite, int frame = 0)`.
- Produces (Sprite): `normalizeTilemaps` ajusta os quadros extras (ARGB32 no tamanho; mais de 15 extras são cortados; `extraFrames` com tamanho diferente de `tiles` é completado com vazios ou cortado; todos vazios → `extraFrames` limpo) e dá às camadas de tilemap uma imagem por fase (`f % tilesetCycle`), dividida entre os quadros da mesma fase; `refreshTilemap(layer)` redesenha cada imagem distinta com o quadro dela; `addFrame` divide a imagem com um quadro da mesma fase ou renderiza uma nova.

- [ ] **Step 1: Testes** em `tst_tilemap.cpp`: `tileFrameHelpers` (peça com 3 quadros: `tileFrameCount == 3`, `tileFrameImage(ts, t, 4)` é o quadro 1, peça inválida → nula, `tilesetCycle` de peças com 2 e 3 quadros == 6), `renderUsesTimelineFrame` (célula com a peça de 2 quadros vermelho/azul: render no frame 0 vermelho, frame 1 azul, frame 2 vermelho), `animatedLayerHasCelPerPhase` (3 quadros na linha do tempo, peça de 2 quadros: `sameCel(l,0,2)` verdadeiro, `sameCel(l,0,1)` falso, cel 1 mostra o quadro 1), `normalizeFitsAndTrimsFrames` (17 extras → 15; extra 8×8 numa peça 16×16 vira 16×16 ARGB32; `extraFrames` com tamanho menor que `tiles` é completado), `addFrameFollowsPhase` (peça de 2 quadros, `addFrame` duas vezes: o quadro 2 divide a cel com o 0 e o 1 mostra o quadro 1 da peça).
- [ ] **Step 2:** rodar `tst_tilemap` → FAIL (símbolos ausentes).
- [ ] **Step 3:** implementar em `Tilemap.cpp` e `Sprite.cpp` conforme as Interfaces.
- [ ] **Step 4:** `tst_tilemap` PASS; suíte verde.
- [ ] **Step 5:** commit `feat: quadros nas peças e tilemap renderizado por quadro`.

### Task 2: Pintura por quadro de peça e operações de animar

**Files:**
- Modify: `src/core/Document.h/.cpp`, `src/core/TilemapOps.h/.cpp`
- Test: `tests/tst_tilemapops.cpp`

**Interfaces:**
- Consumes: Task 1.
- Produces (TilemapOps.h):
  - `bool setTileFrameCount(Document&, int tile, int count)` — count limitado a 1–16; quadros novos copiam o último; diminuir apaga do fim; se o sprite tem menos quadros que count, acrescenta quadros ligados ao último (como `addLinkedFrame`) na mesma estrutura; um passo "Animar peça" (count > 1) ou "Parar animação" (count == 1); false sem mudança ou peça inválida.
  - `bool setTerrainFrameCount(Document&, int terrain, int count)` — o mesmo nas peças válidas do terreno; passo "Animar terreno".
  - `deleteTile` tira os quadros da peça; `addTile`, `importTiles`, `addTerrain` mantêm `extraFrames` alinhado (itens vazios).
- Produces (Document): `syncTilemap(int layer, int frame, const QRect&)` — compara com `tileFrameImage(ts, tile, frame)`, grava no quadro `frame mod N` e redesenha as células com essa peça em toda imagem distinta (de qualquer camada de tilemap) cujo quadro mostra esse quadro da peça.

- [ ] **Step 1: Testes** em `tst_tilemapops.cpp`: `paintingAnimatedTileEditsItsFrame` (peça de 2 quadros, pintar no quadro 1 → quadro 1 da peça muda, quadro 0 igual, cel do quadro 0 sem o pixel), `animatedCopiesFollowInSameFrame` (a peça em duas células: as duas mudam no quadro 1), `undoRestoresTileFrame`, `animateTileAddsLinkedFrames` (sprite com 1 quadro e camada comum pintada; `setTileFrameCount(doc, 0, 4)` → 4 quadros, camada comum com `sameCel` em todos, `undoText() == "Animar peça"`, um undo volta 1 quadro e peça parada), `shrinkDropsEndFrames` (4 → 2 guarda os quadros 0 e 1), `stopAnimationKeepsFirst` (texto "Parar animação"), `animateTerrainAnimatesItsTiles` (as 15 peças do terreno com 3 quadros, peça solta parada, texto "Animar terreno"), `deleteAnimatedTileRemovesFrames` (`extraFrames` com um item a menos e os quadros das outras peças no lugar), `deleteFramesKeepsTileFrames` (peça de 4 quadros, apagar quadros da linha do tempo até 2, pintar no quadro 1: não trava e `tileFrameCount == 4`), `linkedPaletteRecolorsAllTileFrames` (paleta ligada, peça de 2 quadros com a cor em ambos, trocar a cor → os dois quadros mudam), `emptyCellDiscardsInAnyFrame` (pintar célula vazia no quadro 1 → descartado e `tilePixelsDiscarded`).
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar.
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: pintar e animar peças por quadro`.

### Task 3: Quadros das peças no .pxa

**Files:**
- Modify: `src/core/PxaFormat.cpp`
- Test: `tests/tst_pxa.cpp`

**Interfaces:**
- Consumes: Task 1 (`extraFrames`, `kMaxTileFrames`).
- Produces: no JSON do tileset, só quando alguma peça anima, `"frames": [N por peça]` e `"framesFile": "tileset-frames.png"` — folha de 16 colunas com todos os quadros extras em ordem (peça 0 quadros 1…, peça 1…). Leitura: contagem fora de 1–16 é limitada; lista curta → 1 nas que faltam; folha ausente ou de tamanho diferente de `16·tw × linhas·th` → quadros extras descartados (arquivo abre); o limite de pixels do tileset conta os quadros.

- [ ] **Step 1: Testes** em `tst_pxa.cpp`: `animatedTilesetRoundTrip` (peça 0 com 3 quadros e peça 1 parada: depois de salvar e abrir, pixels de todos os quadros iguais), `staticTilesetWritesNoFrames` (JSON sem "frames", zip sem `tileset-frames.png`), `missingFramesSheetKeepsStill` (JSON com frames e sem a folha → abre, peças paradas), `frameCountsClamped` (frames [40, 0] → 16 e 1 com folha correspondente ao total limitado; se não bater, paradas).
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar.
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: quadros das peças no .pxa`.

### Task 4: Peças animadas na exportação Godot

**Files:**
- Modify: `src/core/GodotExport.h/.cpp`
- Test: `tests/tst_godotexport.cpp`

**Interfaces:**
- Consumes: Task 1.
- Produces: `godotAtlasImage(const Tileset&)` com W × (maior N) colunas (W = colunas do bloco de hoje): o quadro k de uma peça em `coords + (k·W, 0)`; `exportGodotTilemap` escreve, para cada peça animada e antes de `x:y/0 = 0`, `x:y/animation_separation = Vector2i(W - 1, 0)` e `x:y/animation_frame_k/duration = <segundos>` (k = 0…N−1; duração do quadro `k mod F` / 1000, formatada como as cores).

- [ ] **Step 1: Testes** em `tst_godotexport.cpp`: `atlasHasFramePlanes` (sem terrenos, W = 8; peça 0 com 3 quadros → imagem de largura `8·3·tw` e altura `th`; pixels do quadro 2 em `(16·tw, 0)`), `tresHasAnimationKeys` (texto exato `"0:0/animation_separation = Vector2i(7, 0)\n0:0/animation_frame_0/duration = 0.1\n0:0/animation_frame_1/duration = 0.25\n0:0/animation_frame_2/duration = 0.1\n0:0/0 = 0\n"` com quadros de 100 e 250 ms), `animatedTerrainAndLooseFit` (terreno com peças de 2 quadros + peça solta de 3 + camada oculta: para cada peça, toda célula `coords + k·W` cabe nas colunas e linhas da folha), `staticExportUnchanged` (sem animação: nenhuma linha `animation_` e largura igual à de hoje).
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar.
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: peças animadas na exportação Godot`.

### Task 5: Painel, diálogo, janela e README

**Files:**
- Modify: `src/ui/TilemapDialogs.h/.cpp`, `src/ui/TilesetPanel.h/.cpp`, `src/ui/MainWindow.h/.cpp`, `README.md`
- Test: `tests/tst_tilesetpanel.cpp`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: Tasks 1–2.
- Produces:
  - `TileAnimationDialog(int current, const QString& title, QWidget* parent = nullptr)`, spin `tileFramesSpin` 2–16 (abre em current se > 1, senão 4), `int frameCount() const`.
  - `TilesetPanel`: botões `tileAnimate` ("Animar…"), `tileStop` ("Parar"; chama `setTileFrameCount(doc, tile, 1)`), `terrainAnimate` ("Animar terreno…"); sinais `animateTileRequested(int tile)`, `animateTerrainRequested(int terrain)`; `void setCurrentFrame(int frame)` — miniaturas mostram `tileFrameImage(ts, i, frame)` e, com N > 1, a marca com N no canto; dica do item "Peça %1 — %2 quadros".
  - `MainWindow`: hook `std::function<std::optional<int>(int current, const QString& title)> askTileFrames`; animar peça/terreno chama `setTileFrameCount`/`setTerrainFrameCount`; status "Peça animada com %1 quadros." e "Terreno \"%1\" animado com %2 quadros."; o quadro atual da timeline vai para `tilesetPanel_->setCurrentFrame`.
  - README: subseção "Peças animadas" na seção do tilemap (passo a passo, `f mod N`, dica do múltiplo, exportação Godot) e tirar qualquer menção a "não anima".

- [ ] **Step 1: Testes**: `tst_tilesetpanel`: `animateButtonsFollowChoice` (sem peça: Animar/Parar desabilitados; peça parada: Animar habilitado e Parar não; terreno escolhido: Animar terreno habilitado), `stopReturnsToOneFrame`, `iconFollowsTimelineFrame` (peça vermelho/azul: `setCurrentFrame(1)` muda o pixel central da miniatura para azul), `animateSignals` (cliques emitem os sinais com a peça e o terreno escolhidos). `tst_mainwindow`: `animateTileFromPanel` (hook devolve 4 → peça com 4 quadros, sprite com 4 quadros, `undoText() == "Animar peça"`, status), `animateTerrainFromPanel`, `undoAnimateOnLastFrame` (no quadro 4 criado pelo animar, desfazer → `canvas()->currentFrame() == 0` e sem travar).
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar.
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: animar peças no painel Tileset`.

## Fechamento

- `ctest --preset dev` → 100% verde.
- Captura: mapa com água animada em dois quadros lado a lado e o painel Tileset com a marca de quadros.
- Exportar um sprite com peça animada e conferir no `.tres` as linhas de animação e a largura da folha.
