# ArtLab — Fase 4: Arquivos e exportação — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Exportar spritesheet PNG + JSON, GIF animado e PNGs soltos (escala 1×–10×, camadas visíveis ou todas, intervalo de quadros); importar PNG, sequência de PNGs e spritesheet fatiado por grade; paletas `.gpl`/`.hex`; autosave de recuperação a cada 2 minutos com oferta de restaurar; arquivos recentes; limites ao abrir `.pxa`.

**Architecture:** Tudo que lê ou grava arquivo fica em `artlab_core` (QtCore + QtGui), testável sem janela: `Export`, `GifEncoder` (codificador próprio, sem dependência nova), `Import`, `PaletteFiles`, `Recovery`. A UI ganha `ExportDialog` e `SliceDialog`, e a `MainWindow` liga menus, ganchos de teste, timer de autosave e lista de recentes (`QSettings`). Toda gravação usa `QSaveFile` (nunca deixa arquivo pela metade).

**Tech Stack:** C++20, Qt 6.8.3 (Core, Gui, Widgets, Test), miniz (já no projeto), CMake + Ninja, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-16-artlab-design.md` (seções 5.8, 5.9, 6 e 8). Base: fase 3 no `main`.

## Global Constraints

- Tudo das fases 1–3 continua valendo (C++20, Qt ≥ 6.5, `artlab_core` sem QtWidgets, pt-BR por `tr()`, cada operação é um passo de desfazer, docks e layout salvos).
- Exportação: escala inteira **1× a 10×**, sempre vizinho mais próximo; padrão só **camadas visíveis**; intervalo de quadros (padrão todos).
- Spritesheet: **em linha, em coluna ou em grade (N colunas)**, espaçamento opcional entre células, mais um **JSON** com o retângulo e a duração de cada quadro.
- GIF: respeita as durações (resolução de 10 ms do formato), **loop infinito** e **transparência** (alfa < 128 vira transparente).
- PNGs soltos: `nome_000.png`, `nome_001.png`… (pelo menos 3 dígitos).
- Importar: PNG único (vira sprite), sequência de PNGs (vira quadros, ordem natural do nome), spritesheet PNG fatiado por grade.
- Autosave de recuperação **a cada 2 minutos** (só se houver mudança), numa pasta de recuperação; depois de um travamento o programa oferece restaurar.
- Lista de arquivos recentes (10). Pergunta antes de fechar com alterações (já existe).
- Gravação segura em tudo que o programa escreve (`QSaveFile`).
- Desempenho (spec 6): abrir e salvar 256×256 com 20 camadas e 100 quadros em menos de 1 s (build de release; o teste usa limite de 3 s porque o CI compila em Debug).
- Nenhuma dependência nova: o GIF é codificado pelo próprio projeto.

## Review Focus

1. **Destino de exportação ruim** (pasta inexistente, sem permissão, arquivo aberto): mensagem de erro clara, nada gravado pela metade, documento intacto. → testes nas Tasks 1, 2 e 8.
2. **GIF com mais de 255 cores, pixels semitransparentes, um quadro só, durações extremas (1 ms e 60000 ms)**: GIF válido que o Qt lê de volta com o número de quadros e atrasos certos. → testes na Task 2.
3. **Importação ruim** (tamanhos diferentes na sequência, imagem maior que 2048, arquivo que não é imagem, célula maior que a imagem, seleção vazia): erro claro e o documento atual fica como estava. → testes nas Tasks 3 e 8.
4. **Recuperação com duas janelas abertas ou arquivo de recuperação corrompido**: a sessão viva não é oferecida como "travada"; arquivo corrompido não trava o programa e é descartável. → testes nas Tasks 6 e 8.
5. **`.pxa` hostil ou enorme** (camadas/quadros demais, cels demais, durações e onion fora da faixa): recusado ou limitado, sem alocação gigante. → testes na Task 5.

---

## Estrutura de arquivos

```
src/core/
  Composite.h/.cpp        (modificado) compositeFrame(..., includeHidden)
  Export.h/.cpp           opções, quadros, spritesheet + JSON, PNGs soltos, GIF
  GifEncoder.h/.cpp       GIF89a: quantização, LZW, loop, transparência
  Import.h/.cpp           PNG, sequência, spritesheet fatiado
  PaletteFiles.h/.cpp     .gpl e .hex
  Recovery.h/.cpp         sessão de recuperação (autosave) e órfãos
  Sprite.h                (modificado) kMaxLayers, kMaxFrames, kMaxProjectPixels
  Document.h              (modificado) markUnsaved()
  PxaFormat.cpp           (modificado) limites e valores limitados ao abrir
  LayerOps.cpp FrameOps.cpp (modificados) respeitam os limites
src/ui/
  ExportDialog.h/.cpp     diálogo Exportar
  SliceDialog.h/.cpp      diálogo Fatiar spritesheet
  TimelinePanel.cpp LayersPanel.cpp (modificados) ignoram -1 no limite
  MainWindow.h/.cpp       (modificado) menus, ganchos, recentes, autosave, restaurar
src/app/main.cpp          (modificado) offerRecovery() depois de mostrar a janela
tests/
  tst_export.cpp tst_gif.cpp tst_import.cpp tst_palettefiles.cpp tst_recovery.cpp tst_exportdialog.cpp
  (modificados) tst_pxa.cpp tst_frameops.cpp tst_layerops.cpp tst_timelinepanel.cpp tst_mainwindow.cpp
```

Todo `.cpp` novo entra no `CMakeLists.txt` da sua biblioteca; todo teste novo ganha `artlab_add_test(<nome>)` (ou `UI`).

---

### Task 1: Exportar quadros, spritesheet + JSON e PNGs soltos

**Files:**
- Modify: `src/core/Composite.h/.cpp`
- Create: `src/core/Export.h/.cpp`
- Test: `tests/tst_export.cpp`

**Interfaces:**
- Produces:
```cpp
// Composite.h
QImage compositeFrame(const Sprite& sprite, int frame, bool includeHidden = false);
// Export.h
constexpr int kMinExportScale = 1, kMaxExportScale = 10;
struct ExportOptions { int scale = 1; bool visibleOnly = true; int firstFrame = 0; int lastFrame = -1; // -1 = último
                       bool operator==(const ExportOptions&) const = default; };
enum class SheetLayout { Row, Column, Grid };
struct SheetOptions { SheetLayout layout = SheetLayout::Row; int columns = 4; int spacing = 0;
                      bool operator==(const SheetOptions&) const = default; };
QList<int> exportFrameList(const Sprite&, const ExportOptions&);           // intervalo limitado ao sprite; nunca vazio
QImage renderExportFrame(const Sprite&, int frame, const ExportOptions&);  // ARGB32, tamanho × escala (limitada 1–10)
QList<QRect> layoutSheet(int count, QSize cell, const SheetOptions&, QSize* sheetSize); // colunas limitadas a 1..count
QImage buildSpritesheet(const Sprite&, const ExportOptions&, const SheetOptions&, QList<QRect>* rects);
QByteArray spritesheetJson(const Sprite&, const ExportOptions&, const QList<QRect>& rects,
                           const QString& imageFileName, QSize sheetSize);
QStringList pngSequencePaths(const QString& basePath, int count);           // "d/nome.png" → d/nome_000.png…
bool exportSpritesheet(const Sprite&, const QString& pngPath, const ExportOptions&, const SheetOptions&, QString* error);
bool exportPngSequence(const Sprite&, const QString& basePath, const ExportOptions&, QString* error);
```
JSON (UTF-8, indentado): `{"frames":[{"filename":"nome_000","frame":{"x":0,"y":0,"w":W,"h":H},"duration":100},…],"meta":{"app":"ArtLab","image":"nome.png","size":{"w":SW,"h":SH},"scale":S}}`, um item por quadro exportado, na ordem, `filename` sequencial a partir de 000 com o nome-base do PNG. O `.json` vai ao lado do PNG com o mesmo nome-base. Espaçamento só **entre** células. Erros em pt-BR: "Não foi possível gravar \"%1\"." (com o nome do arquivo).

- [ ] **Step 1: Escrever os testes que falham** (sprite 4×2, camadas A (visível) e B (oculta), 3 quadros de 100/200/300 ms; A pinta o pixel (0,0) de vermelho/verde/azul por quadro; B pinta (1,0) de branco)

```cpp
void frameListClampsRange()      { /* padrão {0,1,2}; first 1,last 1 → {1}; first 5 → {2}; last 99 → até 2; first 2,last 0 → {2} */ }
void renderScalesNearest()       { /* scale 3 → 12×6; bloco 3×3 em (0,0) vermelho; scale 0 → 1×; 11 → 10× */ }
void hiddenLayersFollowOption()  { /* visibleOnly → (1,0) transparente; false → branco */ }
void sheetRowColumnGrid()        { /* Row: 12×2 com rects x=0,4,8; Column: 4×6; Grid 2 colunas: 8×4, rect[2]=(0,2,4,2) */ }
void sheetSpacingBetweenCells()  { /* Row spacing 2 → 16×2, rects x=0,6,12 */ }
void jsonHasRectsAndDurations()  { /* scale 2, Row: frames[1] = {"filename":"heroi_001","frame":{x:8,y:0,w:8,h:4},"duration":200}; meta.image "heroi.png", size 24×4, scale 2 */ }
void exportSpritesheetWritesBoth(){ /* grava heroi.png e heroi.json; PNG relido 12×2 com o pixel (4,0) verde */ }
void pngSequenceNames()          { /* pngSequencePaths("d/x.png",3) = d/x_000.png…; 1200 quadros → x_0000.png; sem extensão também vira .png */ }
void exportPngSequenceWrites()   { /* intervalo 1..2 → 2 arquivos x_000 (verde) e x_001 (azul) */ }
void exportToMissingDirFails()   { /* pasta inexistente → false, erro com o nome do arquivo, nada criado */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`Export.h` não existe).
- [ ] **Step 3: Implementar** `compositeFrame(..., includeHidden)` e `Export`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: spritesheet, JSON and PNG sequence export"`

---

### Task 2: GIF animado

**Files:**
- Create: `src/core/GifEncoder.h/.cpp`
- Modify: `src/core/Export.h/.cpp` (`exportGif`)
- Test: `tests/tst_gif.cpp`

**Interfaces:**
- Consumes: Task 1 (`exportFrameList`, `renderExportFrame`).
- Produces:
```cpp
struct GifFrame { QImage image; int durationMs = 100; };
int gifDelayCentiseconds(int ms);              // round(ms/10), limitado a 1–65535
QByteArray encodeGif(const QList<GifFrame>& frames); // vazio se a lista for vazia ou os tamanhos diferirem
bool exportGif(const Sprite&, const QString& path, const ExportOptions&, QString* error);
```
Formato fixado: `GIF89a`, tela do tamanho do primeiro quadro, sem tabela global, extensão `NETSCAPE2.0` com repetição 0 (infinito); por quadro uma Graphic Control Extension (descarte 2 = restaurar ao fundo, transparência ligada só quando o quadro tem pixel transparente, índice transparente = último da tabela) e uma tabela de cores **local** (tamanho potência de 2, mínimo 2). Pixel com alfa < 128 → transparente; senão opaco com a cor RGB. Até 255 cores opacas: exatas. Mais que isso: **median cut** até 255 e cada pixel vai para a cor mais próxima da sua caixa. LZW com código inicial = bits da tabela (mínimo 2), *clear* no começo e quando o dicionário chega a 4096.

- [ ] **Step 1: Escrever os testes que falham** (leitura pelo `QImageReader` do próprio Qt; `QVERIFY(QImageReader::supportedImageFormats().contains("gif"))`)

```cpp
void delayRounding()              { /* 100→10, 15→2, 4→1, 0→1, 60000→6000 */ }
void roundTripFramesAndDelays()   { /* 3 quadros 4×4 (vermelho, verde, azul) com 100/250/30 ms → imageCount 3; nextImageDelay 100,250,30; pixels iguais */ }
void loopsForever()               { /* reader.loopCount() == -1 */ }
void transparencyKept()           { /* pixel alfa 0 e outro alfa 100 → lidos com alfa 0; alfa 200 → opaco com a cor */ }
void singleFrame()                { /* 1 quadro → imageCount 1, pixels certos */ }
void manyColorsQuantized()        { /* 64×64 com 4096 cores (gradiente) → lê; cada canal a no máximo 24 do original */ }
void largeFrameLzwResets()        { /* 300×300 ruído de 200 cores → lê igual (força o clear do dicionário) */ }
void mismatchedSizesGiveEmpty()   { /* 4×4 e 5×5 → encodeGif vazio */ }
void exportGifUsesRangeAndScale() { /* sprite da Task 1, intervalo 1..2, escala 2 → 2 quadros 8×4, atrasos 200 e 300 */ }
void exportGifMissingDirFails()   { /* false com mensagem */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`GifEncoder.h`).
- [ ] **Step 3: Implementar** `GifEncoder` e `exportGif`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: animated GIF encoder and export"`

---

### Task 3: Importar PNG, sequência e spritesheet

**Files:**
- Create: `src/core/Import.h/.cpp`
- Test: `tests/tst_import.cpp`

**Interfaces:**
- Produces:
```cpp
bool naturalLess(const QString& a, const QString& b);   // "f2" < "f10"; sem diferenciar maiúsculas
std::unique_ptr<Sprite> importPng(const QString& path, QString* error);
std::unique_ptr<Sprite> importPngSequence(QStringList paths, QString* error); // ordena pelo nome do arquivo
struct SliceOptions { int cellWidth = 16; int cellHeight = 16; int margin = 0; int spacing = 0; bool dropEmptyAtEnd = true;
                      bool operator==(const SliceOptions&) const = default; };
int sliceCount(QSize image, const SliceOptions&);       // colunas × linhas inteiras; 0 se nada cabe
std::unique_ptr<Sprite> importSpritesheet(const QString& path, const SliceOptions&, QString* error);
```
Regras: o sprite criado tem 1 camada ("Camada 1"), paleta padrão, quadros de 100 ms, cels ARGB32 (cel totalmente transparente fica nula). Células da grade: começam em `margin`, passo `cell + spacing`, lidas linha a linha; `colunas = (W − 2·margin + spacing) / (cellW + spacing)`. `dropEmptyAtEnd` tira as células totalmente transparentes do fim (sobra ao menos uma). Erros (pt-BR): "Não foi possível abrir a imagem \"%1\"." · "A imagem \"%1\" passa de 2048×2048 pixels." · "As imagens da sequência precisam ter o mesmo tamanho: \"%1\" é diferente." · "Nenhum quadro cabe na imagem com esse tamanho de célula." · "Nenhuma imagem escolhida." · "Mais de %1 quadros." (`Sprite::kMaxFrames`, Task 5; até lá use 9999 por uma constante local que a Task 5 substitui).

- [ ] **Step 1: Escrever os testes que falham** (PNGs gerados no `QTemporaryDir`)

```cpp
void naturalOrder()                { /* sort de {"f10","f2","F1","f1b"} → {"F1","f1b","f2","f10"} */ }
void pngBecomesSprite()            { /* 5×3 com (4,2) vermelho → sprite 5×3, 1 camada, 1 quadro, pixel certo */ }
void transparentPngGivesNullCel()  { /* PNG todo transparente → cel nula */ }
void notAnImageFails()             { /* texto com extensão .png → nullptr e erro com o nome */ }
void tooLargeFails()               { /* 2049×1 → erro "passa de 2048×2048" */ }
void sequenceSortsNaturally()      { /* f_10 (azul), f_2 (verde), f_1 (vermelho) → quadros vermelho, verde, azul */ }
void sequenceSizeMismatchFails()   { /* 4×4 e 5×4 → erro citando o segundo arquivo */ }
void emptySequenceFails()          { /* {} → "Nenhuma imagem escolhida." */ }
void sliceCountFormula()           { /* 64×32, 16×16 → 8; margin 1 spacing 2 em 70×36 → 4×2=8; célula 100 → 0 */ }
void spritesheetSlices()           { /* 48×16 com 3 células 16×16 de cores diferentes → 3 quadros 16×16 nas cores certas */ }
void spritesheetDropsEmptyTail()   { /* 4 células, a última transparente → 3 quadros; dropEmptyAtEnd=false → 4 */ }
void spritesheetCellTooBigFails()  { /* célula 32×32 em 16×16 → erro "Nenhum quadro cabe" */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `Import`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: import PNG, PNG sequence and sliced spritesheet"`

---

### Task 4: Paletas `.gpl` e `.hex`

**Files:**
- Create: `src/core/PaletteFiles.h/.cpp`
- Test: `tests/tst_palettefiles.cpp`

**Interfaces:**
- Produces:
```cpp
QList<QRgb> loadPaletteFile(const QString& path, QString* error); // pela extensão (.gpl/.hex); vazio em erro
bool savePaletteFile(const QList<QRgb>& colors, const QString& path, QString* error);
```
Formatos: **.gpl** — primeira linha `GIMP Palette`; linhas `Name:`/`Columns:` e as começadas por `#` são ignoradas na leitura; cada cor `R G B [nome]` (0–255, separados por espaço ou tab). Gravação: `GIMP Palette\nName: ArtLab\nColumns: 16\n#\n` e uma linha `%3d %3d %3d\t#rrggbb` por cor. **.hex** — uma cor `rrggbb` por linha (aceita `#` e maiúsculas na leitura; linhas vazias ignoradas); gravação em minúsculas sem `#`. Cores lidas sempre opacas; o alfa é descartado ao gravar. Erros: extensão desconhecida, arquivo ilegível, linha inválida (com o número da linha), nenhuma cor, mais de 256 cores (`kMaxPaletteColors`).

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void gplRoundTrip()          { /* 3 cores → salvar .gpl → carregar igual (opacas) */ }
void hexRoundTrip()          { /* idem .hex; arquivo gravado == "ff0000\n00ff00\n0000ff\n" */ }
void gplReadsGimpFile()      { /* texto real do GIMP com Name, Columns, comentários e nomes → 2 cores */ }
void hexAcceptsHashAndCase() { /* "#FF8800\n\n00aaff\n" → 2 cores */ }
void badLineReportsNumber()  { /* .hex com "zzz" na linha 2 → erro contém "2" */ }
void notGplHeaderFails()     { /* .gpl sem "GIMP Palette" → erro */ }
void tooManyColorsFails()    { /* 257 linhas → erro */ }
void unknownExtensionFails() { /* .act → erro */ }
void alphaDroppedOnSave()    { /* cor com alfa 0 salva e relida opaca */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `PaletteFiles`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: GIMP and hex palette files"`

---

### Task 5: Limites ao abrir e desempenho do `.pxa`

**Files:**
- Modify: `src/core/Sprite.h`, `src/core/PxaFormat.cpp`, `src/core/LayerOps.cpp`, `src/core/FrameOps.cpp`, `src/core/Import.cpp` (troca a constante local), `src/ui/TimelinePanel.cpp`, `src/ui/LayersPanel.cpp`
- Test: `tests/tst_pxa.cpp`, `tests/tst_layerops.cpp`, `tests/tst_frameops.cpp`, `tests/tst_timelinepanel.cpp`

**Interfaces:**
- Produces: em `Sprite`: `static constexpr int kMaxLayers = 256; static constexpr int kMaxFrames = 9999; static constexpr qint64 kMaxProjectPixels = qint64(1) << 28;` (pixels somados de todas as cels não nulas).

Comportamento fixado:
- `addLayer`/`duplicateLayer` devolvem −1 com `kMaxLayers` camadas; `addFrame` devolve −1 com `kMaxFrames` quadros; nada entra no histórico. Painéis ignoram o −1 (não mudam o atual).
- `loadPxa`: mais de `kMaxLayers` camadas ou `kMaxFrames` quadros → erro "O projeto passa do limite de %1 camadas e %2 quadros."; cels × largura × altura acima de `kMaxProjectPixels` → erro "O projeto é grande demais para abrir." (checado **antes** de decodificar os PNGs); duração limitada a 1–60000; onion antes/depois a 0–10; paleta com mais de 256 cores → arquivo corrompido.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_pxa
void tooManyLayersRejected()     { /* project.json com 257 camadas → nullptr e mensagem do limite */ }
void tooManyFramesRejected()     { /* 10000 quadros → idem */ }
void hugeCelCountRejected()      { /* 2048×2048, 1 camada, 65 quadros com 65 cels listadas (PNGs ausentes) → "grande demais" (não "corrompido") */ }
void valuesClampedOnLoad()       { /* duração 0 → 1; 999999 → 60000; onion before 50 → 10 */ }
void largeProjectIsFast()        { /* 256×256, 20 camadas, 100 quadros, cada cel com um retângulo e uma linha → salvar < 3000 ms e abrir < 3000 ms (QElapsedTimer); imprime os tempos com qInfo */ }
// tst_layerops / tst_frameops
void addLayerStopsAtLimit()      { /* 256 camadas → addLayer e duplicateLayer devolvem -1, pilha sem passo novo */ }
void addFrameStopsAtLimit()      { /* 9999 quadros → addFrame -1 */ }
// tst_timelinepanel
void addAtLimitKeepsCurrent()    { /* documento com 9999 quadros; atual 5; addFrameButton → atual continua 5 */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev && ctest --preset dev` → Expected: os testes novos falham (constantes e limites não existem).
- [ ] **Step 3: Implementar** os limites, a checagem antes de decodificar e o −1 nos painéis.
- [ ] **Step 4: Medir** — rodar `tst_pxa largeProjectIsFast` e ler os tempos. Expected: salvar e abrir abaixo de 1 s nesta máquina. Se passar de 1 s, perfilar (codificação PNG costuma ser o gargalo) e ajustar a compressão (`QImageWriter::setCompression`) antes de seguir; registrar o tempo no ledger.
- [ ] **Step 5: Rodar tudo** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 6: Commit** — `git commit -m "Core: project limits on open and large-project timing"`

---

### Task 6: Sessão de recuperação

**Files:**
- Create: `src/core/Recovery.h/.cpp`
- Modify: `src/core/Document.h` (`markUnsaved`)
- Test: `tests/tst_recovery.cpp`

**Interfaces:**
- Consumes: `savePxa`/`loadPxa`.
- Produces:
```cpp
// Document.h
void markUnsaved();   // undoStack().resetClean(): fica "modificado" até salvar
// Recovery.h
struct RecoveryEntry { QString id; QString projectFile; QString originalPath; QString name; QDateTime savedAt; };
class RecoverySession {
public:
    explicit RecoverySession(const QString& dir);  // cria a pasta; id = QUuid; segura <id>.lock (QLockFile) enquanto existe
    ~RecoverySession();                            // saída normal: apaga os próprios arquivos e solta a trava
    QString id() const;
    bool isActive() const;                         // pasta criada e trava obtida
    bool save(const Sprite&, const QString& originalPath, const QString& name, QString* error); // <id>.pxa + <id>.json
    void clear();                                  // apaga <id>.pxa e <id>.json
    bool hasSnapshot() const;
    static QString defaultDir();                   // QStandardPaths::AppLocalDataLocation + "/recuperacao"
    static QList<RecoveryEntry> orphans(const QString& dir); // .json de sessões sem trava viva; mais recente primeiro
    static void discard(const QString& dir, const QString& id); // apaga .pxa/.json/.lock do id
};
```
`<id>.json`: `{"version":1,"original":"…","name":"…","saved":"<ISO 8601 UTC>"}`. Órfão = existe `<id>.json` e a `QLockFile` de `<id>.lock` pode ser obtida (sessão morta ou sem trava); a trava obtida é solta na hora. `.json` ilegível vira entrada com `name` = id e `savedAt` inválido (o restaurar falha com mensagem e permite descartar).

- [ ] **Step 1: Escrever os testes que falham** (pasta no `QTemporaryDir`)

```cpp
void saveWritesProjectAndInfo()   { /* save → <id>.pxa abre igual; <id>.json com original e nome; hasSnapshot() */ }
void liveSessionIsNotOrphan()     { /* sessão viva salva → orphans() vazio */ }
void deadSessionIsOrphan()        { /* .pxa + .json escritos à mão sem trava → orphans() com 1 entrada, campos lidos */ }
void orphansNewestFirst()         { /* dois órfãos com datas diferentes → o mais novo primeiro */ }
void cleanExitRemovesFiles()      { /* sessão salva e destruída → pasta sem .pxa/.json/.lock */ }
void clearRemovesSnapshot()       { /* save; clear → !hasSnapshot(), arquivos sumiram, sessão continua ativa */ }
void discardRemovesOrphan()       { /* discard(id) → orphans() vazio */ }
void corruptInfoStillListed()     { /* .json com lixo → entrada listada, savedAt inválido */ }
void unwritableDirIsInactive()    { /* dir = arquivo comum (não pasta) → !isActive(); save devolve false com erro */ }
void markUnsavedMakesModified()   { /* Document novo: !isModified(); markUnsaved → isModified(); markSaved → limpo */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `RecoverySession` e `markUnsaved`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: crash recovery session with lock files"`

---

### Task 7: Diálogos Exportar e Fatiar

**Files:**
- Create: `src/ui/ExportDialog.h/.cpp`, `src/ui/SliceDialog.h/.cpp`
- Test: `tests/tst_exportdialog.cpp` (`UI`; cobre os dois diálogos)

**Interfaces:**
- Consumes: Tasks 1–3 (`ExportOptions`, `SheetOptions`, `layoutSheet`, `SliceOptions`, `sliceCount`).
- Produces:
```cpp
enum class ExportKind { Spritesheet, Gif, PngSequence };
struct ExportRequest { ExportKind kind = ExportKind::Spritesheet; QString path; ExportOptions options; SheetOptions sheet;
                       bool operator==(const ExportRequest&) const = default; };
class ExportDialog : public QDialog { Q_OBJECT
public:
    ExportDialog(const Sprite& sprite, const ExportRequest& initial, QWidget* parent = nullptr);
    ExportRequest request() const;
    std::function<QString(const QString& suggested, ExportKind kind)> askPath; // botão "Escolher…"; "" = cancelou
};
class SliceDialog : public QDialog { Q_OBJECT
public:
    explicit SliceDialog(const QImage& image, QWidget* parent = nullptr);
    SliceOptions options() const;
};
```
ExportDialog (título "Exportar"): `kindCombo` ("Spritesheet PNG", "GIF animado", "PNGs soltos"), `pathEdit`, `browseButton` ("Escolher…"), `scaleSpin` (1–10, sufixo "×"), `visibleOnlyCheck` ("Só camadas visíveis", marcado), `fromSpin`/`toSpin` (1..quadros, mostrados a partir de 1; `from` > `to` puxa o outro), `layoutCombo` ("Em linha", "Em coluna", "Em grade"), `columnsSpin` (1–999, habilitado só em grade), `spacingSpin` (0–64, sufixo " px"), opções de spritesheet num `sheetGroup` habilitado só para Spritesheet, `sizeLabel` ("Resultado: %1×%2 px" — folha inteira ou um quadro), botão OK "Exportar" desabilitado com caminho vazio. Trocar o tipo troca a extensão do caminho (`.png`/`.gif`).
SliceDialog (título "Importar spritesheet"): `cellWidthSpin`/`cellHeightSpin` (1–2048, padrão `min(16, lado da imagem)`), `marginSpin`, `spacingSpin` (0–512), `dropEmptyCheck` ("Ignorar células vazias no fim", marcado), `countLabel` ("%1 quadros"), `slicePreview` (imagem em escala inteira até caber em 256 px, com a grade por cima), OK desabilitado quando `sliceCount` é 0.

- [ ] **Step 1: Escrever os testes que falham** (sprite 8×8 com 5 quadros)

```cpp
void exportDefaults()             { /* kind Spritesheet, escala 1, visíveis, from 1, to 5, Row, spacing 0; request() == initial com lastFrame 4 */ }
void exportFieldsMapToRequest()   { /* GIF, escala 3, visíveis desmarcado, 2..4 → options {3,false,1,3} e kind Gif */ }
void kindChangesExtension()       { /* caminho "a/x.png" → GIF → "a/x.gif" → PNGs soltos → "a/x.png" */ }
void sheetControlsFollowKind()    { /* GIF → sheetGroup desabilitado; Spritesheet + "Em grade" → columnsSpin habilitado */ }
void sizeLabelShowsResult()       { /* Row escala 2, 5 quadros → "Resultado: 80×16 px"; GIF → "Resultado: 16×16 px" */ }
void rangeStaysOrdered()          { /* to=2 e from=4 → to vira 4 */ }
void okNeedsPath()                { /* caminho vazio → OK desabilitado */ }
void browseUsesHook()             { /* askPath devolve "b/y.gif" → pathEdit; "" → não muda */ }
void sliceCountsCells()           { /* imagem 64×32: padrão 16 → "8 quadros"; célula 100 → OK desabilitado */ }
void sliceOptionsMapped()         { /* 8×8, margin 1, spacing 2, desmarcado → options() igual */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** os dois diálogos.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "UI: export and spritesheet slice dialogs"`

---

### Task 8: Janela: importar, exportar, paletas, recentes e recuperação

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`, `src/app/main.cpp`
- Test: `tests/tst_mainwindow.cpp` (casos novos; `menusHaveExactTexts` e `shortcutsMatchSpecOnEveryPlatform` atualizados)

**Interfaces:**
- Consumes: Tasks 1–7.
- Produces na `MainWindow`:
```cpp
void autosaveNow();      // o que o timer de 2 min chama
void offerRecovery();    // main.cpp chama depois de show(); pergunta pelo órfão mais novo
QStringList recentFiles() const;
// ganchos (padrão = diálogos reais)
std::function<QStringList(const QString& title, const QString& filter, bool multiple)> askOpenPaths; // vazio = cancelou
std::function<QString(const QString& title, const QString& suggested, const QString& filter)> askSaveFile;
std::function<std::optional<ExportRequest>(const ExportRequest& initial)> askExport;
std::function<std::optional<SliceOptions>(const QImage& image)> askSlice;
std::function<QMessageBox::StandardButton(const RecoveryEntry& entry)> askRestore; // Yes = restaurar, Discard = descartar, outro = depois
```

Montagem fixada:
- Menu **Arquivo**: Novo…, Abrir…, **Abrir recente** ▸ (até 10, "&1 nome.pxa" com o caminho no tooltip; —; "Limpar lista"; vazio → item desabilitado "Nenhum arquivo recente"), Salvar, Salvar como…, —, **Importar** ▸ (PNG…, Sequência de PNGs…, Spritesheet…), **Exportar…** (Ctrl+E), —, Importar paleta…, Exportar paleta…, —, Sair.
- Recentes em `QSettings` "arquivos/recentes" (mais recente primeiro, sem repetição, 10 no máximo); entram ao abrir e ao salvar com sucesso; abrir um que sumiu → `showError("O arquivo \"%1\" não existe mais.")` e sai da lista.
- Importar: pergunta sobre alterações (`maybeSave`) antes; em erro mostra a mensagem e mantém o documento; em sucesso vira documento novo "Sem título" marcado como não salvo (`markUnsaved`). Spritesheet: abre a imagem, chama `askSlice` e importa com as opções.
- Exportar: confirma o que estiver em andamento (`finishInteraction`), chama `askExport` com o último pedido da sessão (caminho sugerido: pasta do documento + nome-base + extensão do tipo) e chama a função de exportação do tipo; erro → `showError`; sucesso → mensagem na barra de status "Exportado: %1" por 5 s.
- Paleta: importar `.gpl`/`.hex` → `setPaletteColors` (um passo de desfazer); exportar → `savePaletteFile`.
- Recuperação: `RecoverySession` da janela em `RecoverySession::defaultDir()`; `QTimer` de 120000 ms chama `autosaveNow()`, que só grava se o documento estiver modificado e mudou desde o último autosave (índice da pilha + documento); salvar com sucesso e fechar a janela limpam a recuperação. `offerRecovery()`: para o órfão mais novo, `askRestore` → Yes: `loadPxa` do órfão, documento com o caminho original, marcado como não salvo, e o órfão é descartado (erro ao abrir → mensagem e descarta); Discard: descarta; outro: deixa para a próxima vez.

- [ ] **Step 1: Escrever os testes que falham** (`QStandardPaths::setTestModeEnabled(true)` no `initTestCase`; `init()` limpa a pasta de recuperação e a chave "arquivos")

```cpp
void fileMenuHasImportExport()       { /* textos: "Abrir recente","Importar","PNG…","Sequência de PNGs…","Spritesheet…","Exportar…","Importar paleta…","Exportar paleta…","Limpar lista"; Exportar… = Ctrl+E */ }
void exportSpritesheetFromMenu()     { /* 2 quadros; askExport devolve Spritesheet em tmp/s.png → s.png e s.json existem; status "Exportado: s.png" */ }
void exportGifFromMenu()             { /* GIF em tmp/a.gif → QImageReader imageCount 2 */ }
void exportPngSequenceFromMenu()     { /* tmp/q.png → q_000.png e q_001.png */ }
void exportErrorShowsMessage()       { /* caminho em pasta inexistente → errors tem 1 mensagem */ }
void exportCancelDoesNothing()       { /* askExport devolve nullopt → nenhum arquivo, nenhum erro */ }
void importPngCreatesDocument()      { /* askOpenPaths → png 5×3 → documento 5×3, modificado, título "Sem título[*] — ArtLab" */ }
void importSequenceFromMenu()        { /* 3 PNGs → 3 quadros em ordem natural */ }
void importSpritesheetUsesSlice()    { /* 32×16 → askSlice 16×16 → 2 quadros */ }
void importErrorKeepsDocument()      { /* sequência com tamanhos diferentes → erro e o documento é o mesmo ponteiro */ }
void importAsksToSaveChanges()       { /* documento modificado, resposta Cancel → nada importado */ }
void paletteImportExport()           { /* importar .hex com 2 cores → paleta com 2 cores e 1 passo; desfazer volta; exportar .gpl grava as cores atuais */ }
void recentFilesTrackOpenAndSave()   { /* salvar a.pxa e b.pxa → recentFiles() == {b, a}; ações "1 b.pxa","2 a.pxa"; acionar a 2 abre a */ }
void recentMissingFileIsRemoved()    { /* apagar a.pxa e acionar → erro "não existe mais" e sai da lista */ }
void clearRecentList()               { /* "Limpar lista" → recentFiles() vazio e item "Nenhum arquivo recente" desabilitado */ }
void autosaveOnlyWhenChanged()       { /* sem mudança → nada na pasta; pintar → autosaveNow → <id>.pxa existe; autosaveNow de novo sem mudar não regrava (data do arquivo igual) */ }
void saveClearsRecovery()            { /* pintar, autosaveNow, salvar → pasta sem .pxa */ }
void closeClearsRecovery()           { /* pintar, autosaveNow, fechar com Discard → pasta sem .pxa nem .json */ }
void offerRecoveryRestores()         { /* órfão escrito à mão (sprite com pixel azul, original "x/y.pxa"); askRestore Yes → pixel azul, filePath "x/y.pxa", modificado; órfão sumiu */ }
void offerRecoveryDiscardAndLater()  { /* Discard → órfão some; outro órfão com resposta Cancel → continua lá */ }
void offerRecoveryCorruptFile()      { /* .pxa com lixo; Yes → mensagem de erro, documento intacto, órfão descartado */ }
void otherWindowIsNotOffered()       { /* duas MainWindow; a primeira pinta e faz autosave; a segunda offerRecovery → askRestore não é chamado */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (ganchos e métodos não existem).
- [ ] **Step 3: Implementar** a montagem na `MainWindow` e `offerRecovery()` no `main.cpp` depois de `window.show()`.
- [ ] **Step 4: Rodar todos os testes** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Ver o programa rodando** — `timeout 3 env QT_QPA_PLATFORM=offscreen ./build/dev/src/app/artlab; echo $?` → `124`. Exportar o sprite da captura como spritesheet, GIF e PNGs soltos num diretório temporário (teste `screenshot` estendido quando `ARTLAB_SCREENSHOT` está definido: grava também `<captura>-sheet.png`, `.json` e `.gif`) e conferir os arquivos.
- [ ] **Step 6: Commit, push e CI** — `git commit -m "UI: import, export, palettes, recent files and crash recovery"`, `git push` e esperar `success` nas duas plataformas.

---

## Fora desta fase (vai para as próximas)

Temas Cripta de Pedra e Grimório Sangrento, fontes pixeladas, ícones e efeitos (fase 5). Instaladores, AppImage e zip do Windows (fase 6). Importar sequência ou spritesheet como quadros do documento aberto, exportar por tags e camadas separadas (fora da v1).
