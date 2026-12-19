# Resoluções + tilemap com autotile (Godot) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Mais tamanhos no Novo sprite e camadas de tilemap com peças editadas no mapa, autotile por cantos e exportação para Godot 4.

**Architecture:** O núcleo (`src/core/Tilemap*`) guarda o tileset no `Sprite` e a grade em `LayerInfo::tilemap`; o `Sprite` renderiza a grade numa cel única ligada a todos os quadros. `Document::notifyPixelsChanged` sincroniza pixels pintados com as peças. A UI ganha duas ferramentas, um painel Tileset, um menu Tilemap e a exportação Godot.

**Tech Stack:** C++20, Qt 6 Widgets, QtTest, CMake presets.

**Spec:** `docs/superpowers/specs/2026-12-19-tilemap-autotile-design.md`

## Global Constraints

- Textos de interface em pt-BR; linhas com até ~120 colunas; comentários em pt-BR.
- Toda edição que muda grade ou tileset passa pelo desfazer (`beginEdit`/`push` de estrutura); pixels por `PaintCommand`.
- Máscara de cantos: TL=1, TR=2, BL=4, BR=8; molde 4×4 por linha `[8,12,6,1] [14,15,13,4] [3,11,7,9] [0,10,5,2]`.
- Tamanhos de peça: 8, 16, 24, 32, 48, 64; limite de 1024 peças; leitura aceita 1–256.
- Godot: `format=3`, `terrain_set_0/mode = 1`, fonte 0, alternativa 0, `tile_map_data` versão 0 + 12 bytes por célula LE.
- Testes: `export QT_ROOT=$HOME/Qt/6.8.3/gcc_64; ctest --preset dev` (75 hoje, todos verdes); `artlab_add_test(nome [UI])`.

## Review Focus

- Pintar por cima de duas cópias da mesma peça num traço e desfazer: as duas voltam ao original e a peça também.
- Pintar numa célula vazia: os pixels somem (não ficam "fantasmas" em quadros nem no arquivo) e o status avisa.
- Adicionar/apagar/mover quadro com camada de tilemap: todos os quadros continuam mostrando o mapa.
- `.pxa` com tileset corrompido (índices fora, terreno com peça repetida, tamanho 0) abre sem travar.
- Exportação Godot com camada oculta, nome com caracteres estranhos e peças sem terreno.

---

### Task 1: Tamanhos no Novo sprite

**Files:**
- Modify: `src/ui/NewSpriteDialog.h`, `src/ui/NewSpriteDialog.cpp`
- Test: `tests/tst_newspritedialog.cpp`

**Interfaces:**
- Produces: `struct SizePreset { QString group; QString label; QSize size; }`, `const QList<SizePreset>& spriteSizePresets()` e `QList<int> tileSizeChoices()` (= {8,16,24,32,48,64}) em `NewSpriteDialog.h`; combo `sizeCombo` (último item "Personalizado"); QSettings `newSprite/width`/`newSprite/height`.

- [ ] **Step 1: Testes** `presetsCoverGroups` (há itens com 160×144, 16×32, 640×360 e 8×8; grupos "Personagens e objetos", "Tiles", "Telas de jogo"), `comboFillsSize` (escolher "160×144" → spins 160/144), `editingSpinSelectsCustom` (mudar largura → texto atual "Personalizado"), `remembersLastSize` (aceitar 48×32 grava QSettings; novo diálogo abre com 48×32; usar `QSettings::setPath` num diretório temporário ou `QStandardPaths::setTestModeEnabled(true)`), título de grupo desabilitado (`model item flags` sem `ItemIsEnabled`).
- [ ] **Step 2:** rodar `tst_newspritedialog` → FAIL (sizeCombo não existe).
- [ ] **Step 3:** implementar: remover os botões de atalho; combo com grupos como itens desabilitados; `accept()` grava QSettings; construtor lê (padrão 32×32, limitado a 1–2048) e seleciona o preset igual ou "Personalizado".
- [ ] **Step 4:** `tst_newspritedialog` → PASS; suíte inteira verde.
- [ ] **Step 5:** commit `feat: mais tamanhos no Novo sprite`.

### Task 2: Núcleo do tilemap e integração no Sprite

**Files:**
- Create: `src/core/Tilemap.h`, `src/core/Tilemap.cpp` (adicionar em `src/core/CMakeLists.txt`)
- Modify: `src/core/Sprite.h`, `src/core/Sprite.cpp`
- Test: `tests/tst_tilemap.cpp` (novo, sem UI)

**Interfaces:**
- Produces (Tilemap.h):
  - `struct TerrainInfo { QString name; QRgb color; std::array<int,16> tiles; }` (tiles[0] sempre −1).
  - `struct Tileset { QSize tileSize; std::vector<QImage> tiles; std::vector<TerrainInfo> terrains; bool isEmpty() const; }`.
  - `struct TilemapGrid { int columns = 0; int rows = 0; std::vector<int> cells; int at(int c, int r) const; }`.
  - `constexpr int kMaxTiles = 1024;` `constexpr std::array<int,16> kTerrainLayout` (máscara por posição 4×4, linha a linha).
  - `QSize tilemapGridSize(QSize sprite, QSize tile)` (teto).
  - `QImage renderTilemap(const TilemapGrid&, const Tileset&, QSize sprite)` (ARGB32 transparente; células −1/inválidas vazias; recorte na borda).
  - `struct TerrainCell { int terrain = -1; int mask = 0; }`; `TerrainCell terrainCellOf(const Tileset&, int tile)`.
  - `QImage terrainGuideTile(QSize tile, QRgb color, int mask)` (quadrantes da máscara preenchidos; tamanhos ímpares: metade arredondada para baixo à esquerda/topo).
  - `bool paintTerrain(TilemapGrid&, const Tileset&, int terrain, QPoint cell, bool erase)` → true se mudou alguma célula.
- Produces (Sprite): `std::optional<TilemapGrid> tilemap` em `LayerInfo` + `bool isTilemap() const`; `Tileset& tileset()`/`const`; `Tileset tileset` em `SpriteStructure`; `void refreshTilemap(int layer)` (re-renderiza na cel compartilhada sem trocar ponteiros); `QRect cellRect(int layer, int c, int r) const` opcional ao construtor.

- [ ] **Step 1: Testes** `gridSizeRoundsUp` (40×20 com peça 16 → 3×2), `renderPlacesTiles` (2 peças coloridas, grade [0,-1,1,…] → pixels certos, borda recortada), `layoutHasEveryMask` (kTerrainLayout é permutação de 0–15), `guideTileFillsCorners` (máscara 9 → TL e BR coloridos, TR e BL transparentes), `paintTerrainSetsNeighbours` (grade 3×3 vazia, pintar (1,1) → centro máscara 15, (2,1) máscara TL|BL=5, (2,2) máscara TL=1), `eraseTerrainClears` (pintar e apagar (1,1) → tudo −1), `paintTerrainKeepsOtherTiles` (vizinha com peça solta não muda), `tilemapLayerSharesOneCel` (camada com tilemap e 3 quadros: `linkedFrames` tem os 3, `cel` = render), `addFrameKeepsTilemap` (`restoreStructure` com cels vazias no quadro novo → o quadro mostra o mapa), `snapshotKeepsTileset` (structureSnapshot/restore devolve tileset e grade).
- [ ] **Step 2:** `tst_tilemap` → FAIL (não compila).
- [ ] **Step 3:** implementar. `paintTerrain`: para as células (cx−1..cx+1, cy−1..cy+1) dentro da grade, ler `terrainCellOf`; só mexer se vazia ou do mesmo terreno; ligar/desligar os cantos compartilhados com a célula pintada (vizinha à direita: TL e BL dela = TR e BR da pintada etc.); máscara 0 → −1, senão `terrain.tiles[mask]`. Em `Sprite::restoreLayers` (e `addFrame`), para cada camada com tilemap: grade redimensionada a `tilemapGridSize` (células novas −1), uma `shared_ptr<QImage>` com `renderTilemap` em todos os quadros. `restoreStructure` restaura o tileset antes das camadas. Construtor de cópia já copia (conferir que a cel continua compartilhada).
- [ ] **Step 4:** `tst_tilemap` → PASS; suíte verde.
- [ ] **Step 5:** commit `feat: núcleo do tilemap e autotile por cantos`.

### Task 3: Sincronizar pixels com as peças + operações de tilemap

**Files:**
- Create: `src/core/TilemapOps.h`, `src/core/TilemapOps.cpp`
- Modify: `src/core/Document.h/.cpp`, `src/core/LayerOps.cpp`, `src/core/FrameOps.cpp`, `src/core/CanvasOps.cpp`
- Test: `tests/tst_tilemapops.cpp` (novo, sem UI)

**Interfaces:**
- Consumes: Task 2.
- Produces:
  - Document: em `notifyPixelsChanged`, se a camada é de tilemap, sincroniza antes de emitir; sinal `void tilePixelsDiscarded()` (pixels pintados em célula vazia).
  - `int addTilemapLayer(Document&, int above, QSize tileSize)` (−1 se tamanho difere de um tileset não vazio ou limites); nome "Tilemap N".
  - `int addTile(Document&, const QImage& image = {})` (índice; imagem recortada/expandida ao tamanho; −1 sem tileset ou no limite).
  - `bool deleteTile(Document&, int tile)`; `int importTiles(Document&, const QImage& sheet)` (quantas entraram).
  - `int addTerrain(Document&, int layer, const QString& name, QRgb color)` (índice do terreno; cria 15 peças guia; carimba o 4×4 no primeiro espaço vazio da camada se houver; `bool* stamped` opcional como último parâmetro).
  - `class TilemapStroke { TilemapStroke(Document&, int layer); bool isActive() const; void stampTile(QPoint cell, int tile); void paintTerrain(QPoint cell, int terrain, bool erase); bool finish(const QString& text); }` — muda a grade direto e re-renderiza durante o traço; `finish` empilha um comando de estrutura (nada se não mudou).
  - `linkCels`/`unlinkCels` e `mergeLayerDown` recusam camadas de tilemap; `scaleSprite` recusa com erro "Redimensionar não funciona com camadas de tilemap."; `resizeCanvas` desloca a grade por `round(offset/tile)`.

- [ ] **Step 1: Testes** `paintingCopiesUpdatesAllCells` (duas células com a peça 0, `StrokeSession` pinta um pixel na primeira → a segunda mostra o pixel e `tileset().tiles[0]` também), `undoRestoresTileAndCopies` (o mesmo + `undo()` → peça e cópias originais; traço cruzando as duas cópias também), `paintingEmptyCellDiscards` (pixel em célula −1 continua transparente; `QSignalSpy` de `tilePixelsDiscarded` = 1), `addTilemapLayerSizes` (sprite 40×24, peça 16 → grade 3×2; segunda camada com outro tamanho e tileset não vazio → −1), `deleteTileRemaps` (grade [0,1,2] apagar 1 → [0,−1,1]; terreno com 1 → −1), `importTilesSkipsEmpty` (folha 48×16 com o meio transparente → 2 peças), `addTerrainStampsTemplate` (camada 4×4 → 15 peças novas, grade = layout com −1 na máscara 0; desfazer volta tudo), `tileStrokeIsOneUndo` (stamp em 3 células, finish, undo → grade original), `terrainStrokePicksMasks`, `mergeRefusesTilemap`, `scaleRefusesTilemap`, `resizeCanvasShiftsGrid` (ancora à direita em +16 px com peça 16 → células deslocam 1 coluna).
- [ ] **Step 2:** `tst_tilemapops` → FAIL.
- [ ] **Step 3:** implementar a sincronização ("mudança vence"): para cada peça, uma cópia de trabalho; para cada célula com peça na área avisada, cada pixel da interseção diferente da peça atual vai para a cópia; células vazias com pixels não transparentes → limpar a área e emitir `tilePixelsDiscarded`; depois gravar as peças mudadas e re-renderizar (na cel compartilhada) todas as células de todas as camadas de tilemap que usam essas peças, emitindo `pixelsChanged` para essas áreas (sem nova sincronização).
- [ ] **Step 4:** `tst_tilemapops` → PASS; suíte verde.
- [ ] **Step 5:** commit `feat: peças editadas no mapa e operações de tilemap`.

### Task 4: Tileset e tilemap no .pxa

**Files:**
- Modify: `src/core/PxaFormat.cpp`
- Test: `tests/tst_pxa.cpp`

**Interfaces:**
- Consumes: Task 2.
- Produces: JSON `tileset` {tileWidth, tileHeight, count, terrains[{name, color "#rrggbb", tiles[16]}]} + `tileset.png` (16 colunas) no zip; camada `"tilemap": {columns, rows, cells}` sem cels gravadas.

- [ ] **Step 1: Testes** `tilemapRoundTrip` (tileset 2 peças + 1 terreno + camada de tilemap em 2 quadros → reabrir igual: peças pixel a pixel, grade, terreno, cel do quadro 1 = mapa), `badTilesetTolerated` (JSON editado: célula 99, terreno com peça repetida, tamanho 0 → abre; célula −1; encaixe repetido −1; tamanho 0 → sem tileset e camada comum).
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar no padrão de `variantsToJson`/`readVariants`; contar o PNG do tileset no limite de pixels do projeto.
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: tilemap no arquivo .pxa`.

### Task 5: Exportação para Godot 4

**Files:**
- Create: `src/core/GodotExport.h`, `src/core/GodotExport.cpp`
- Test: `tests/tst_godotexport.cpp` (novo, sem UI)

**Interfaces:**
- Consumes: Task 2.
- Produces: `QList<QPoint> godotAtlasCoords(const Tileset&)` (por peça); `QImage godotAtlasImage(const Tileset&)`; `QByteArray godotTileMapData(const TilemapGrid&, const QList<QPoint>& coords)`; `QStringList godotExportPaths(const QString& basePath)` (= `<base>_tileset.png`, `<base>_tileset.tres`, `<base>.tscn`); `bool exportGodotTilemap(const Sprite&, const QString& basePath, QString* error)`; `bool hasTilemapLayer(const Sprite&)`.

- [ ] **Step 1: Testes** `atlasPutsTerrainBlocks` (1 terreno + 2 peças soltas → peça da máscara 15 em (1,1), soltas em (0,4) e (1,4)), `tileMapDataBytes` (grade 2×1 [−1, t] → 2+12 bytes: versão 0, x=1, y=0, fonte 0, atlas, alt 0, LE), `tresHasTerrain` (texto contém `format=3`, `tile_size = Vector2i(16, 16)`, `terrain_set_0/mode = 1`, `terrain_set_0/terrain_0/name = "Grama"`, `1:1/0/terrain = 0`, `/terrains_peering_bit/top_left_corner = 0`, peça de máscara 1 com `terrain = -1`), `tscnHasLayers` (um `type="TileMapLayer"` por camada, nome saneado, `visible = false` na oculta, `tile_map_data = PackedByteArray(`), `exportWritesThreeFiles`.
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar (cor do terreno em `Color(r, g, b, 1)` com 3 casas; nomes: só letras/dígitos/_ , vazio → "Camada N"; repetidos ganham sufixo `_2`).
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: exportar tilemap para Godot 4`.

### Task 6: Ferramentas de peça e de terreno no canvas

**Files:**
- Modify: `src/ui/CanvasView.h`, `src/ui/CanvasView.cpp`
- Test: `tests/tst_canvasview.cpp`

**Interfaces:**
- Consumes: Task 3 (`TilemapStroke`).
- Produces: `Tool::TileBrush`, `Tool::TerrainBrush`; `void setCurrentTile(int)`, `int currentTile() const`, `void setCurrentTerrain(int)`, `int currentTerrain() const`; sinal `void tilemapToolRefused()` (camada atual não é de tilemap); grade de peças desenhada sobre a camada de tilemap atual.

- [ ] **Step 1: Testes** `tileBrushStampsCells` (arrastar por 2 células → grade com a peça; botão direito esvazia; um desfazer), `terrainBrushPaints` (clique numa célula → máscara 15 no centro), `tilemapToolsRefuseNormalLayer` (camada comum → nada muda e `tilemapToolRefused` emitido).
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar: `Drag::Tilemap` com `std::unique_ptr<TilemapStroke>`; célula = pixel / tamanho da peça; ignora fora da grade; `finish` na soltura com textos "Carimbar peça"/"Pintar terreno".
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: pincel de peça e de terreno`.

### Task 7: Painel Tileset e diálogos

**Files:**
- Create: `src/ui/TilesetPanel.h/.cpp`, `src/ui/TilemapDialogs.h/.cpp` (adicionar em `src/ui/CMakeLists.txt`)
- Test: `tests/tst_tilesetpanel.cpp` (novo, UI)

**Interfaces:**
- Consumes: Tasks 2–3.
- Produces:
  - `TilesetPanel(QWidget*)`, `setDocument(Document*)`, `setCurrentLayer(int)`; objectNames `tileList` (QListWidget em ícones), `tileAdd`, `tileFromSelection`, `tileDelete`, `tileImport`, `terrainList`, `terrainAdd`; sinais `tileChosen(int)`, `terrainChosen(int)`, `importRequested()`, `terrainRequested()`, `tileFromSelectionRequested()`; botões desabilitados sem tileset/camada de tilemap.
  - `NewTilemapLayerDialog` (combo `tileSizeCombo` com `tileSizeChoices()`; `setFixedSize(QSize)` desabilita o combo; `tileSize()`); `NewTerrainDialog` (`terrainName`, `terrainColor`; `name()`, `color()`; padrão "Terreno N").
- [ ] **Step 1: Testes** `listsTilesAndFollowsDocument` (2 peças → 2 itens; `addTile` no documento → 3), `addAndDeleteButtons` (clique em `tileAdd` → peça nova escolhida; `tileDelete` apaga a escolhida), `terrainListEmitsChoice`, `buttonsDisabledWithoutTilemap`, `newLayerDialogFixedSize`, `terrainDialogDefaults`.
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar (atualiza em `layersChanged` e `pixelsChanged` de camada de tilemap; ícones ampliados sem suavização).
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: painel Tileset e diálogos de tilemap`.

### Task 8: Janela, exportação e README

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`, `src/ui/ExportDialog.h/.cpp`, `src/ui/LayersPanel.cpp`, `README.md`
- Test: `tests/tst_mainwindow.cpp`, `tests/tst_exportdialog.cpp`, `tests/tst_layerspanel.cpp`

**Interfaces:**
- Consumes: Tasks 1–7.
- Produces: menu "Tilemap" (entre Quadro e Ver): "Nova camada de tilemap…" (`tilemap-new-layer`), "Novo terreno…" (`tilemap-new-terrain`), "Importar tileset…" (`tilemap-import`); ações de ferramenta "Pincel de peça"/"Pincel de terreno" na barra; dock "Tileset"; `ExportKind::GodotTilemap` no combo (desabilitado sem camada de tilemap) → `exportGodotTilemap`; hooks `askTilemapLayer`, `askTerrain`, `askTilesetImage`; status em `tilePixelsDiscarded` ("Pinte sobre uma peça: células vazias do tilemap não guardam pixels.") e em `tilemapToolRefused`; marca "▦" no nome da camada de tilemap no painel Camadas.

- [ ] **Step 1: Testes** `tilemapMenuCreatesLayer` (hook devolve 16 → camada de tilemap atual, dock com 0 peças), `tilemapToolsFollowPanel` (escolher peça no painel → `canvas->currentTile()`), `exportGodotWritesFiles` (camada de tilemap + exportar Godot → 3 arquivos), `newTerrainFromMenu`, `menusHaveExactTexts` atualizado; `tst_exportdialog::godotKindNeedsTilemap`; `tst_layerspanel::marksTilemapLayer`.
- [ ] **Step 2:** FAIL.
- [ ] **Step 3:** implementar; README: seção "### Tilemap e autotile" antes de "## Compilar" com o passo a passo e os limites do spec.
- [ ] **Step 4:** PASS; suíte verde.
- [ ] **Step 5:** commit `feat: menu Tilemap, painel e exportação Godot na janela`.

## Fechamento

- `ctest --preset dev` → 100% verde (esperado: 79 testes).
- Capturas: Novo sprite com o combo aberto; mapa com terreno pintado e o painel Tileset.
- Abrir os arquivos exportados e conferir a estrutura do `.tres`/`.tscn` contra o spec (sem Godot no ambiente).
