# ArtLab — Fase 3: Animação — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Quadros e timeline completos (adicionar vazio ou duplicado, apagar, reordenar, duração por quadro e em vários quadros de uma vez), tocar e pausar com loop (Enter), quadro anterior/próximo (vírgula e ponto), onion skin com quadros antes/depois, opacidade e cores distintas, e o painel Prévia que toca a animação em escala inteira, independente do quadro editado.

**Architecture:** Segue as fases 1 e 2. Operações de quadro ficam em `artlab_core` como comandos de instantâneo da estrutura inteira (camadas + quadros + cels; `QImage` compartilhado deixa isso barato) e avisam antes de mudar (`structureAboutToChange`) para o canvas confirmar o que estiver em andamento. A lógica de tempo da reprodução é pura (durações → quadro no instante t) e o `AnimationPlayer` (QtCore) usa um relógio injetável, para testar sem esperar. Onion skin é calculado no core (quais quadros, com que cor e opacidade) e desenhado só na tela. A UI ganha `TimelinePanel` e `PreviewPanel` em docks embaixo.

**Tech Stack:** C++20, Qt 6.8.3 (Widgets, Test), CMake + Ninja, GitHub Actions. Nenhuma dependência nova.

**Spec:** `docs/superpowers/specs/2026-12-16-artlab-design.md` (seções 5, 5.6, 5.7, 6 e 8). Base: fase 2 no `main` (`docs/superpowers/plans/2026-12-16-artlab-fase2-ferramentas.md`).

## Global Constraints

- Tudo das Global Constraints das fases 1 e 2 continua valendo (C++20, Qt ≥ 6.5, `artlab_core` sem QtWidgets, só RGBA, vizinho mais próximo, pt-BR por `tr()`, cada operação é **um** passo de desfazer, operações que não mudam nada não entram no histórico, docks movíveis/soltáveis/fecháveis com layout salvo).
- Sempre existe ao menos **um quadro**. Duração por quadro em ms, padrão **100**, limitada a **1–60000**.
- Quadro novo (vazio ou duplicado) entra **logo depois** do quadro atual e herda a duração dele.
- Tocar/pausar **Enter**, com loop. Quadro anterior **vírgula (,)**, próximo **ponto (.)**, ambos dão a volta (do último vai ao primeiro e vice-versa).
- Onion skin: N quadros antes e N depois (padrão **1 e 1**, máximo **10**), opacidade ajustável (padrão **30%**), antes em vermelho `#e0434f` e depois em azul `#5cc8ff`. Sem dar a volta. Só na tela: nunca altera pixels do documento.
- Prévia: escala inteira **1×–8×**, vizinho mais próximo, toca em loop, independente do quadro editado.
- Desempenho (spec 6): 256×256 com 20 camadas e 100 quadros toca a 60 fps — a Prévia guarda os compostos por quadro e só refaz os que mudaram.

## Review Focus

1. **Quadro atual fora da faixa** depois de apagar o último quadro, desfazer "Novo quadro" ou abrir outro documento: canvas, timeline, Prévia e player limitam o índice e nada acessa cel inexistente. → testes em Tasks 1, 3, 4, 5 e 6.
2. **Enter digitado num campo** (duração, nome da camada) não toca a animação; **Enter com conteúdo solto** confirma o solto e não toca. → testes em Tasks 3 e 6.
3. **Operação de quadro com traço, forma ou conteúdo solto em andamento**, ou durante a reprodução: o que estava em andamento é confirmado antes e o histórico fica coerente. → testes em Tasks 1, 3 e 6.
4. **Onion skin nas bordas** (quadro 0 com 3 antes, último quadro com 3 depois), desligado, ou com camadas ocultas: sem travar, sem desenhar nada fora da faixa, sem mudar pixels do documento. → testes em Tasks 2 e 3.
5. **Durações extremas** (0, negativo, 999999) e edição em vários quadros: valores limitados, um passo só, e a reprodução usa a duração nova na hora. → testes em Tasks 1, 2 e 4.

---

## Estrutura de arquivos

```
src/core/
  Sprite.h/.cpp           (modificado) SpriteStructure, structureSnapshot, restoreStructure
  Document.h/.cpp         (modificado) structureAboutToChange (renomeia layersAboutToChange), framesChanged, onionChanged, setOnion
  LayerOps.cpp            (modificado) usa structureAboutToChange
  FrameOps.h/.cpp         operações de quadro com desfazer
  Onion.h/.cpp            onionFrames, onionSilhouette
  Playback.h/.cpp         frameDurations, frameStartMs, frameAtMs
  AnimationPlayer.h/.cpp  reprodução com relógio injetável (QtCore)
src/ui/
  CanvasView.h/.cpp       (modificado) onion skin, framesChanged, Enter/Esc com prioridade, interactionStarted
  TimelinePanel.h/.cpp    painel Quadros
  PreviewPanel.h/.cpp     painel Prévia
  MainWindow.h/.cpp       (modificado) docks Quadros e Prévia, menu Quadro, atalhos, reprodução
tests/
  tst_frameops.cpp tst_onion.cpp tst_playback.cpp tst_timelinepanel.cpp tst_previewpanel.cpp
  (modificados) tst_canvasview.cpp tst_mainwindow.cpp
```

Todo `.cpp` novo entra no `CMakeLists.txt` da sua biblioteca; todo teste novo ganha `artlab_add_test(<nome>)` (ou `UI`).

---

### Task 1: Operações de quadro

**Files:**
- Modify: `src/core/Sprite.h/.cpp`, `src/core/Document.h`, `src/core/LayerOps.cpp`, `src/ui/CanvasView.cpp`
- Create: `src/core/FrameOps.h/.cpp`
- Test: `tests/tst_frameops.cpp`

**Interfaces:**
- Consumes: fase 2 (`LayerData`, `layersSnapshot`, `notifyLayersAboutToChange`).
- Produces:
```cpp
// Sprite
struct SpriteStructure { std::vector<LayerData> layers; std::vector<FrameInfo> frames; };
SpriteStructure structureSnapshot() const;
void restoreStructure(SpriteStructure s);   // ao menos 1 camada e 1 quadro; cada camada com frames.size() cels
// Document
void notifyStructureAboutToChange();  signal structureAboutToChange();   // substitui layersAboutToChange (LayerOps e CanvasView passam a usar este)
void notifyFramesChanged();           signal framesChanged();
void setOnion(const OnionSettings& o); signal onionChanged();            // não entra no desfazer; ignora se igual; limita before/after 0–10 e opacidade 0–100
// FrameOps.h — cada função empilha um passo e devolve false/-1 se não fizer nada
constexpr int kMinFrameMs = 1, kMaxFrameMs = 60000;
int  addFrame(Document& doc, int after, bool duplicate);    // "Novo quadro" / "Duplicar quadro"; entra em after+1 com a duração de `after`; devolve o índice
bool deleteFrame(Document& doc, int frame);                 // "Apagar quadro"; recusa se for o único
bool moveFrame(Document& doc, int from, int to);            // "Mover quadro"
bool setFrameDuration(Document& doc, const QList<int>& frames, int ms); // "Duração do quadro"; limita; recusa lista vazia, índice inválido ou nada a mudar; chamadas seguidas com a mesma lista de quadros se fundem
```

Regras fixadas: um único comando de instantâneo (`structureSnapshot` antes e depois) para todas as operações; undo/redo chamam `restoreStructure` e depois `notifyLayersChanged()` e `notifyFramesChanged()`. Cada operação chama `notifyStructureAboutToChange()` antes de tirar o instantâneo. Duplicar copia as cels de todas as camadas.

- [ ] **Step 1: Escrever os testes que falham** (sprite 8×8, uma camada; quadros extras com `addFrame` do próprio Sprite quando o teste precisar)

```cpp
void addEmptyAfterCurrent()        { /* 3 quadros, duração do 1 = 250; addFrame(doc,1,false)==2 → 4 quadros, frame(2).durationMs==250, cel(0,2) nula; texto "Novo quadro" */ }
void duplicateCopiesCels()         { /* pixel R no quadro 0; addFrame(doc,0,true)==1 → cel(0,1).pixel==R; mudar a cópia não muda o original; "Duplicar quadro" */ }
void deleteRefusesLastFrame()      { /* 1 quadro → !deleteFrame; 0 passos */ }
void deleteAndUndoRestoresCels()   { /* 3 quadros com pixels distintos; deleteFrame(1) → 2 quadros e o antigo 2 virou 1; undo → 3 quadros iguais ao início */ }
void moveReorders()                { /* quadros A,B,C (durações 10,20,30); moveFrame(0,2) → 20,30,10; moveFrame(0,9)==false */ }
void durationsOnManyFramesIsOneStep(){ /* setFrameDuration({0,2}, 80) → 80,?,80; setFrameDuration({0,2}, 60) → um passo só; undo → durações originais */ }
void durationClampsAndRefuses()    { /* 0 → 1; 999999 → 60000; mesma duração → false; {5} inválido → false; {} → false */ }
void operationsEmitSignals()       { /* QSignalSpy structureAboutToChange e framesChanged: addFrame → 1 e 1; undo → framesChanged 2 */ }
void layerOpsAnnounceStructure()   { /* addLayer → structureAboutToChange 1 */ }
void onionSettingsClampAndNotify() { /* setOnion({before 20, after -1, opacity 150}) → 10, 0, 100; onionChanged 1; mesmo valor → sem sinal; 0 passos */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R frameops` → Expected: falha de compilação (`FrameOps.h` não existe).
- [ ] **Step 3: Implementar** `SpriteStructure`, os sinais do `Document`, `FrameOps`, e trocar `layersAboutToChange` por `structureAboutToChange` em `LayerOps.cpp` e `CanvasView.cpp`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed` (os testes da fase 2 continuam passando).
- [ ] **Step 5: Commit** — `git commit -m "Core: undoable frame operations and onion settings"`

---

### Task 2: Onion skin e tempo de reprodução

**Files:**
- Create: `src/core/Onion.h/.cpp`, `src/core/Playback.h/.cpp`, `src/core/AnimationPlayer.h/.cpp`
- Test: `tests/tst_onion.cpp`, `tests/tst_playback.cpp`

**Interfaces:**
- Consumes: Task 1 (`OnionSettings` limitado).
- Produces:
```cpp
// Onion.h
constexpr QRgb kOnionBefore = qRgb(0xe0, 0x43, 0x4f), kOnionAfter = qRgb(0x5c, 0xc8, 0xff);
struct OnionFrame { int frame; QRgb tint; int opacityPercent; bool operator==(const OnionFrame&) const = default; };
// Quadros a desenhar, do mais longe para o mais perto (antes e depois intercalados por distância decrescente).
// Opacidade do quadro à distância d (1..n): round(settings.opacity × (n − d + 1) / n). Desligado → vazio. Sem dar a volta.
QList<OnionFrame> onionFrames(const OnionSettings& settings, int current, int frameCount);
// Silhueta: cada pixel com a cor `tint` e o alfa original (ARGB32).
QImage onionSilhouette(const QImage& composite, QRgb tint);
// Playback.h
QList<int> frameDurations(const Sprite& sprite);
qint64 frameStartMs(const QList<int>& durations, int frame);           // soma das durações antes de `frame`
int frameAtMs(const QList<int>& durations, qint64 ms, bool loop);       // loop: ms módulo o total; sem loop: para no último
// AnimationPlayer.h (QObject, QtCore)
class AnimationPlayer : public QObject { Q_OBJECT
public:
    explicit AnimationPlayer(QObject* parent = nullptr);
    void setDurations(const QList<int>& durations);   // mantém o quadro atual se ainda existir, senão limita
    void setLoop(bool on);  bool loop() const;
    void play();  void pause();  void toggle();  bool isPlaying() const;
    void setFrame(int frame);  int frame() const;     // setFrame durante a reprodução recomeça a contagem daquele quadro
    void tick();                                      // avança pelo relógio (o timer interno chama a cada 15 ms)
    std::function<qint64()> clock;                    // padrão: QElapsedTimer interno, em ms
signals:
    void frameChanged(int frame);
    void playingChanged(bool playing);
};
```

Regras fixadas: `play()` guarda `inicio = clock() − frameStartMs(durações, frame)`; `tick()` calcula `frameAtMs(durações, clock() − inicio, loop)` e emite `frameChanged` só quando muda; sem loop, ao chegar no fim do último quadro, pausa. Com um quadro só, tocar não emite `frameChanged`.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_onion.cpp
void disabledIsEmpty()            { /* enabled=false → {} */ }
void defaultOneBeforeOneAfter()   { /* (30%, 1, 1), atual 3 de 6 → {{2,before,30},{4,after,30}} */ }
void fadesWithDistance()          { /* (60%, 3, 0), atual 5 → {{2,before,20},{3,before,40},{4,before,60}} */ }
void clampsAtEdges()              { /* (30%, 3, 3), atual 0 de 2 quadros → só o quadro 1 existe, à distância 1 → {{1,after,30}} */ }
void silhouetteKeepsAlpha()       { /* pixel (10,20,30,128) → (0xe0,0x43,0x4f,128); transparente continua 0 */ }
// tst_playback.cpp
void startsAndFrameAt()           { /* durações {100,200,100}: frameStartMs(...,2)==300; frameAtMs(0)=0, 99=0, 100=1, 299=1, 300=2, 399=2 */ }
void loopWraps()                  { /* frameAtMs(400, loop)=0; 450=0; 500=1; sem loop: 400 → 2 */ }
void playerAdvancesWithClock()    { /* relógio falso t; setDurations({100,100,100}); play(); t=150; tick() → frameChanged(1); t=320 → 0 (loop) */ }
void playerStopsWithoutLoop()     { /* setLoop(false); t=1000; tick() → frame 2 e isPlaying()==false; playingChanged(false) */ }
void setFrameWhilePlayingRestarts(){ /* {100,100,100}; play() em t=0; t=50: setFrame(2); t=140: tick → 2; t=160: tick → 0 (o quadro 2 começou em t=50) */ }
void durationsChangeKeepsFrame()  { /* frame 2; setDurations({100,100}) → frame()==1 e frameChanged(1) */ }
void singleFrameNeverChanges()    { /* setDurations({100}); play(); t=999; tick() → nenhum frameChanged */ }
void hundredFramesCompositeFast() { /* sprite 256×256, 20 camadas cheias, 100 quadros: compor os 100 com compositeFrame em < 3000 ms (guarda de regressão) */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "onion|playback"` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `Onion`, `Playback` e `AnimationPlayer`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "Core: onion skin frames and playback timing"`

---

### Task 3: Canvas com onion skin e quadros

**Files:**
- Modify: `src/ui/CanvasView.h/.cpp`
- Test: `tests/tst_canvasview.cpp` (novos casos)

**Interfaces:**
- Consumes: Tasks 1–2.
- Produces: `signals: void interactionStarted();` (emitido ao pressionar com uma ferramenta, não no pan) no `CanvasView`.

Comportamento fixado:
- Pintura: xadrez → silhuetas do onion (`onionFrames` do `doc->sprite().onion()`, cada uma `onionSilhouette(compositeFrame(f), tint)` desenhada com `setOpacity(opacity/100)`) → composto do quadro atual → grades e sobreposições. As silhuetas ficam em cache e são refeitas quando muda o quadro atual, `onionChanged`, `layersChanged`, `framesChanged` ou `pixelsChanged` de um quadro que está no onion.
- `framesChanged`: limita `currentFrame()` a `0..frameCount−1` e recompõe tudo.
- Enter/Return/Esc têm prioridade no canvas (aceita o `ShortcutOverride`) quando há conteúdo solto ou um arrasto de forma/seleção em andamento; fora disso, o canvas deixa o atalho da janela agir.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void onionShowsNeighbourTinted()   { /* 3 quadros; R em (2,2) só no quadro 0; setCurrentFrame(1); onion padrão ligado → grab no centro de (2,2) puxa para vermelho (qRed > qBlue+40) e a cel do quadro 1 continua nula */ }
void onionAfterIsBlue()            { /* R em (3,3) só no quadro 2; atual 1 → grab em (3,3) com qBlue > qRed */ }
void onionOffDrawsNothing()        { /* setOnion(enabled=false) → grab em (2,2) igual ao xadrez (qRed < 0x50) */ }
void onionAtEdgesDoesNotCrash()    { /* setOnion(3,3); atual 0 e depois o último → grab sem travar */ }
void onionFollowsEditsInOtherFrame(){ /* atual 1; pintar (5,5) no quadro 0 com StrokeSession → grab em (5,5) muda */ }
void deletingCurrentFrameClamps()  { /* 2 quadros; setCurrentFrame(1); deleteFrame(doc,1) → currentFrame()==0; grab sem travar */ }
void frameOpCommitsFloating()      { /* conteúdo solto; addFrame(doc,0,false) → hasFloating()==false; passos: Pintar, Mover, Novo quadro */ }
void enterWithFloatingIsCanvasOnly(){ /* QShortcut(Qt::Key_Return) no pai com contador; com conteúdo solto, keyClick(canvas, Return) → solto confirmado e contador 0; sem solto, keyClick → contador 1 */ }
void interactionStartedOnPress()   { /* clique de lápis → 1 sinal; arrasto com botão do meio → nenhum */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R canvasview` → Expected: falha (`interactionStarted` não existe).
- [ ] **Step 3: Implementar** onion, `framesChanged`, `event()` com `ShortcutOverride` e `interactionStarted`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "UI: onion skin on the canvas and frame-aware repaint"`

---

### Task 4: Painel Quadros (timeline)

**Files:**
- Create: `src/ui/TimelinePanel.h/.cpp`
- Test: `tests/tst_timelinepanel.cpp` (`UI`)

**Interfaces:**
- Consumes: Tasks 1–2 (`FrameOps`, `setOnion`, sinais).
- Produces:
```cpp
class TimelinePanel : public QWidget { Q_OBJECT
public:
    explicit TimelinePanel(QWidget* parent = nullptr);
    void setDocument(Document* doc);              // nullptr permitido; atual volta a camada 0, quadro 0
    int currentFrame() const;  void setCurrentFrame(int f);   // limita; seleção de quadros vira só o atual
    int currentLayer() const;  void setCurrentLayer(int l);
    QList<int> selectedFrames() const;            // ordenados; sempre contém o atual
    QRect cellRect(int layer, int frame) const;   // em coordenadas do filho "timelineGrid"
    QRect headerRect(int frame) const;            // idem
    void setPlaying(bool playing);                // só atualiza o botão, sem emitir
signals:
    void currentFrameChanged(int frame);
    void currentLayerChanged(int layer);
    void playToggled(bool play);
};
```

Layout: filho `timelineGrid` desenhado à mão — cabeçalho de 18 px com os números dos quadros (1, 2, 3…) e, abaixo, uma linha por camada (a de cima primeiro), células de 20×20; cel com imagem = círculo cheio, vazia = círculo vazado; célula atual com contorno âmbar; quadros selecionados com o cabeçalho destacado; numa `QScrollArea`. Clique numa célula = camada + quadro atuais. Clique no cabeçalho = quadro atual; **Shift**+clique estende a seleção até ali; **Ctrl**+clique liga/desliga um quadro. Arrastar um cabeçalho até outro = `moveFrame` (o atual acompanha).
Controles: `addFrameButton` ("Novo quadro"), `duplicateFrameButton` ("Duplicar"), `deleteFrameButton` ("Apagar", desabilitado com 1 quadro), `moveFrameLeftButton` ("◀"), `moveFrameRightButton` ("▶"), `playButton` (marcável, "Tocar"/"Pausar"), `durationSpin` (1–60000, sufixo " ms", aplica `setFrameDuration(selectedFrames())`), `fpsLabel` ("%1 fps" com uma casa decimal pelo `QLocale()` padrão, do quadro atual), `onionCheck` ("Onion skin"), `onionBeforeSpin` e `onionAfterSpin` (0–10, "Antes"/"Depois"), `onionOpacitySpin` (0–100, sufixo "%").

- [ ] **Step 1: Escrever os testes que falham** (documento 8×8 com camadas A, B e 3 quadros de 100 ms; R na cel (A, 1))

```cpp
void gridShowsLayersAndFrames()    { /* headerRect(2) válido e cellRect(1,2) abaixo dele; cellRect(0,3) vazio; currentFrame()==0 */ }
void clickingCellSetsLayerAndFrame(){ /* clique em cellRect(1,2) → currentFrameChanged(2) e currentLayerChanged(1); clicar de novo não emite */ }
void shiftAndCtrlSelectFrames()    { /* clique no cabeçalho 0; Shift+clique no 2 → {0,1,2}; Ctrl+clique no 1 → {0,2} */ }
void durationAppliesToSelection()  { /* selecionar {0,2}; durationSpin=250 → durações 250,100,250; 1 passo; fpsLabel == QLocale().toString(4.0,'f',1) + " fps" (atual 2) */ }
void addAndDuplicateFollowNewFrame(){ /* atual 1; addFrameButton → 4 quadros e atual 2; duplicateFrameButton → atual 3 e cel(A,3) igual à do 2 */ }
void deleteDisabledWithOneFrame()  { /* documento de 1 quadro → deleteFrameButton desabilitado */ }
void moveButtonsFollowFrame()      { /* atual 1; moveFrameRightButton → R agora na cel (A,2) e atual 2; moveFrameLeftButton no quadro 0 desabilitado */ }
void dragHeaderReorders()          { /* pressionar no cabeçalho 1, soltar no 0 → R na cel (A,0); 1 passo "Mover quadro" */ }
void onionControlsUpdateDocument() { /* onionBeforeSpin=3 → sprite().onion().before==3; onionCheck desmarcado → enabled false; 0 passos */ }
void followsUndoAndClamps()        { /* atual 2; deleteFrame pelo botão → atual 1; undo → 3 quadros; currentFrame() continua válido */ }
void playButtonEmits()             { /* clicar playButton → playToggled(true); setPlaying(false) → botão desmarcado sem emitir */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R timelinepanel` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `TimelinePanel`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "UI: frames timeline panel"`

---

### Task 5: Painel Prévia

**Files:**
- Create: `src/ui/PreviewPanel.h/.cpp`
- Test: `tests/tst_previewpanel.cpp` (`UI`)

**Interfaces:**
- Consumes: Task 2 (`AnimationPlayer`, `frameDurations`), `compositeFrame`.
- Produces:
```cpp
class PreviewPanel : public QWidget { Q_OBJECT
public:
    explicit PreviewPanel(QWidget* parent = nullptr);
    void setDocument(Document* doc);          // nullptr permitido; volta ao quadro 0
    AnimationPlayer& player();                // para os testes trocarem o relógio
    int scale() const;  void setScale(int s); // 1–8
    int shownFrame() const;
};
```

Layout: filho `previewView` (xadrez + o composto do quadro mostrado, ampliado por `scale` com vizinho mais próximo, centralizado), `previewPlayButton` (marcável, "Tocar"/"Pausar", começa tocando), `previewScaleSpin` (1–8, prefixo "Escala ", sufixo "×", padrão 2). Compostos em cache por quadro; `pixelsChanged(frame)` invalida só aquele quadro; `layersChanged`/`framesChanged` invalidam todos e chamam `player().setDurations(frameDurations(...))`.

- [ ] **Step 1: Escrever os testes que falham** (documento 4×4, 3 quadros de 100 ms, cor distinta no pixel (0,0) de cada quadro; relógio falso)

```cpp
void startsPlayingAndLoops()      { /* isPlaying(); t=150; tick → shownFrame()==1; t=320 → 0 */ }
void independentFromEditor()      { /* setDocument; nada que o editor faça com o quadro atual muda shownFrame() (não há ligação): só o relógio */ }
void scaleResizesImage()          { /* setScale(3) → previewScaleSpin==3; grab do previewView: o bloco 3×3 do pixel (0,0) tem a cor do quadro mostrado */ }
void editsInvalidateOnlyThatFrame(){ /* pausar no quadro 0; mudar o pixel (0,0) do quadro 0 e notifyPixelsChanged → grab mostra a cor nova */ }
void durationsFollowDocument()    { /* setFrameDuration({0}, 300) → t=250 ainda quadro 0 */ }
void deletingFramesClamps()       { /* pausar no 2; deleteFrame(2) → shownFrame()==1 */ }
void nullDocumentIsSafe()         { /* setDocument(nullptr); tick → sem travar */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R previewpanel` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `PreviewPanel`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "UI: animation preview panel"`

---

### Task 6: Janela com timeline, prévia, reprodução e atalhos

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`
- Test: `tests/tst_mainwindow.cpp` (casos novos; `menusHaveExactTexts` e `shortcutsMatchSpecOnEveryPlatform` atualizados)

**Interfaces:**
- Consumes: Tasks 3–5.
- Produces: `TimelinePanel* timelinePanel() const; PreviewPanel* previewPanel() const; AnimationPlayer& player();` na `MainWindow`.

Montagem fixada:
- Docks embaixo: `timelineDock` ("Quadros") e, à direita dele (`splitDockWidget` horizontal), `previewDock` ("Prévia"). Entram em **Ver › Painéis**.
- Menu **Quadro** (entre Imagem e Ver): Novo quadro, Duplicar quadro, Apagar quadro, —, Quadro anterior (`,`), Próximo quadro (`.`), Tocar/Pausar (Enter), —, Onion skin (marcável, espelha `onion().enabled`).
- Enter: a ação Tocar/Pausar tem contexto `Qt::WidgetShortcut` e fica associada ao canvas, ao `timelineGrid` e ao `previewView` — Enter num campo de texto não toca. Vírgula e ponto são atalhos da janela.
- Reprodução no editor: `player()` (um `AnimationPlayer` da janela) → `timelinePanel()->setCurrentFrame`; tocar chama `canvas()->finishInteraction()` antes; `CanvasView::interactionStarted` pausa; `framesChanged` → `player().setDurations`.
- Ligações: `TimelinePanel::currentFrameChanged` → `CanvasView::setCurrentFrame` e `player().setFrame`; `TimelinePanel::currentLayerChanged` ↔ `LayersPanel::setCurrentLayer` (e vice-versa); `playToggled` → tocar/pausar; `player().playingChanged` → `TimelinePanel::setPlaying`. Novo documento → `setDocument` nos dois painéis e pausa.
- Barra de status: `frameLabel` "Quadro %1/%2".

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void menusHaveExactTexts()          { /* barra: {"Arquivo","Editar","Imagem","Quadro","Ver"}; + "Novo quadro","Duplicar quadro","Apagar quadro","Quadro anterior","Próximo quadro","Tocar/Pausar","Onion skin","Quadros","Prévia" */ }
void shortcutsMatchSpecOnEveryPlatform() { /* + Quadro anterior ",", Próximo quadro ".", Tocar/Pausar Enter (Qt::Key_Return) */ }
void docksAtBottom()                { /* dockWidgetArea(timelineDock)==Bottom e (previewDock)==Bottom */ }
void nextPrevWrapAndDriveCanvas()   { /* 3 quadros (Novo quadro ×2); quadro atual 2; "Próximo quadro" → canvas 0 e frameLabel "Quadro 1/3"; "Quadro anterior" → 2 */ }
void enterInCanvasTogglesPlayback() { /* foco no canvas; keyClick Return → player().isPlaying(); de novo → pausa */ }
void enterInTextFieldDoesNotPlay()  { /* foco no durationSpin; keyClick Return → !isPlaying() */ }
void playbackMovesEditorFrame()     { /* relógio falso; 3 quadros; tocar; t=150; tick → canvas currentFrame()==1 e timeline 1 */ }
void drawingPausesPlayback()        { /* tocando; clique de lápis no canvas → !isPlaying() */ }
void deleteFrameWhilePlayingIsSafe(){ /* tocando no quadro 2; "Apagar quadro" → 2 quadros, canvas/timeline/player num quadro válido */ }
void timelineAndLayersShareLayer()  { /* clicar na célula da camada 1 na timeline → layersPanel()->currentLayer()==1 e canvas 1 */ }
void onionMenuMirrorsDocument()     { /* "Onion skin" marcada; desmarcar → onion().enabled==false; onionCheck do painel desmarcado */ }
void screenshot()                   { /* como antes, agora com 3 quadros, onion ligado e a Prévia */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R mainwindow` → Expected: falha de compilação (`timelinePanel()` etc. não existem).
- [ ] **Step 3: Implementar** a montagem na `MainWindow`.
- [ ] **Step 4: Rodar todos os testes** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Ver o programa rodando** — `timeout 3 env QT_QPA_PLATFORM=offscreen ./build/dev/src/app/artlab; echo $?` → `124`. `ARTLAB_SCREENSHOT=<scratch>/fase3.png ctest --preset dev -R mainwindow` e conferir: timeline embaixo com 3 quadros, Prévia à direita dela, onion visível no canvas.
- [ ] **Step 6: Commit, push e CI** — `git commit -m "UI: main window with timeline, preview, playback and frame shortcuts"`, `git push` e esperar `success` nas duas plataformas.

---

## Fora desta fase (vai para as próximas)

Exportar spritesheet/GIF/PNGs, importar PNG/sequência/spritesheet, paletas `.gpl`/`.hex`, autosave de recuperação, arquivos recentes e limites de camadas×quadros ao abrir `.pxa` (fase 4). Temas, ícones e efeitos (fase 5). Instaladores (fase 6). Tags de animação e quadros "linkados" (fora da v1).
