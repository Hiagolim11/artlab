# ArtLab — Fase 1: Fundação — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Um ArtLab que abre, cria um sprite, desenha com lápis e borracha, desfaz e refaz, e salva e reabre arquivos `.pxa`, com compilação e testes automáticos em Windows e Linux.

**Architecture:** Duas bibliotecas e um executável. `artlab_core` (QtCore + QtGui, sem widgets) guarda o modelo do documento, os comandos de desfazer, os algoritmos e o formato `.pxa`, e é testável sem janela. `artlab_ui` (QtWidgets) tem o canvas, a janela principal e os diálogos. `artlab` é só o `main.cpp`. Os testes usam Qt Test, um executável por arquivo, rodando pelo `ctest` com `QT_QPA_PLATFORM=offscreen`.

**Tech Stack:** C++20, Qt 6.8.3 LTS (Widgets, Test), CMake ≥ 3.25 + Ninja, miniz 3.0.2 (zip, MIT), GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-16-artlab-design.md`

### Roteiro de fases (cada fase tem seu próprio plano)
1. **Fundação** (este plano): modelo, lápis/borracha, desfazer, `.pxa`, canvas, janela, CI.
2. **Ferramentas e edição:** balde, linha, retângulo, elipse, seleção/mover/área de transferência, conta-gotas, espelhamento, pixel-perfect, tamanho e ponta do pincel, transformações, grade customizável (ex.: 16×16), painéis Paleta, Camadas e Pincel, todos os atalhos.
3. **Animação:** timeline, durações, tocar/loop, onion skin, painel Prévia, teste de desempenho (256×256, 20 camadas, 100 quadros).
4. **Arquivos e exportação:** importar PNG/sequência/spritesheet, exportar spritesheet+JSON, GIF e PNGs soltos com escala, autosave de recuperação, arquivos recentes.
5. **Temas e efeitos:** pacotes de tema, Cripta de Pedra e Grimório Sangrento, camada de efeitos, Preferências › Aparência, fontes.
6. **Distribuição:** AppImage, zip/instalador do Windows, workflow de release por tag.

## Global Constraints

- C++20, Qt 6 **Widgets** (não QML). Versão mínima do Qt: **6.5 LTS**. Desenvolvimento e CI usam **6.8.3**. O Qt do apt do Ubuntu 24.04 (6.4.2) **não serve**: use o aqtinstall.
- Build com CMake + Ninja. Qt linkado dinamicamente (LGPL).
- Sprite: largura e altura de **1 a 2048** px. Só **RGBA** (`QImage::Format_ARGB32`, não pré-multiplicado).
- Toda ampliação usa **vizinho mais próximo**, nunca interpolação.
- Zoom inteiro de **1× a 64×**. Grade de pixel visível a partir de **8×**.
- Desfazer/refazer ilimitado. Cada traço é **um** passo, e o comando guarda só a região alterada (dirty rect).
- Formato `.pxa`: zip com `project.json` + `cels/<camada>_<quadro>.png`. Tem versão (`"version": 1`). Gravação segura: arquivo temporário + renomear (`QSaveFile`).
- Modelo do documento separado da UI e testável sem janela (`artlab_core` não depende de QtWidgets).
- Interface em pt-BR. Todo texto visível passa por `tr()`, e o texto-fonte já é em português.
- Atalhos desta fase: Lápis **B**, Borracha **E**, trocar cores **X**, Desfazer **Ctrl+Z**, Refazer **Ctrl+Y** e **Ctrl+Shift+Z**, Novo **Ctrl+N**, Abrir **Ctrl+O**, Salvar **Ctrl+S**, Salvar como **Ctrl+Shift+S**, Ajustar à janela **Ctrl+0**, 100% **Ctrl+1**.
- Botão esquerdo pinta com a cor primária e o direito com a secundária.
- Não copiar nome, ícones ou visual do Aseprite.

## Review Focus

1. **Arquivo `.pxa` corrompido, truncado ou de versão mais nova:** abrir mostra uma mensagem de erro e não trava. O documento aberto continua intacto. → testes em Task 5.
2. **Traço que sai do sprite** (mouse arrastado para fora, coordenadas negativas): os pixels de fora são ignorados, sem travar, e desfazer restaura tudo. → teste em Task 4.
3. **Falha ao salvar** (pasta inexistente, caminho que é uma pasta): retorna erro, não deixa arquivo pela metade e o arquivo anterior continua intacto. → teste em Task 5.
4. **Alterações não salvas:** o estado "modificado" acompanha desfazer e refazer até o ponto salvo. Fechar, Novo e Abrir perguntam antes de descartar. → testes em Task 4 e Task 8.
5. **Tamanhos inválidos** (0, negativo, 2049): o sprite não é criado e o diálogo não permite. → testes em Task 2 e Task 8.

---

## Estrutura de arquivos

```
CMakeLists.txt                 raiz: projeto, C++20, subpastas
CMakePresets.json              preset "dev" (Ninja, Debug, Qt via $QT_ROOT)
.gitignore                     build/
.github/workflows/ci.yml       build + testes em ubuntu-24.04 e windows-2022
third_party/miniz/             miniz.c, miniz.h, LICENSE (3.0.2)
src/core/                      biblioteca artlab_core
  Sprite.h/.cpp                LayerInfo, FrameInfo, OnionSettings, Sprite
  Palette.h/.cpp               Palette + paleta padrão de 32 cores
  NewSprite.h/.cpp             NewSpriteOptions, createSprite()
  Composite.h/.cpp             compositeFrame()
  LineAlgorithms.h/.cpp        linePoints()
  Document.h/.cpp              Document (sprite + QUndoStack + caminho)
  PaintCommand.h/.cpp          QUndoCommand de pintura com dirty rect
  StrokeSession.h/.cpp         traço de lápis/borracha → PaintCommand
  PxaFormat.h/.cpp             savePxa(), loadPxa()
  ViewTransform.h/.cpp         zoom/pan, conversão tela↔pixel
src/ui/                        biblioteca artlab_ui
  CanvasView.h/.cpp            widget do canvas
  NewSpriteDialog.h/.cpp       diálogo Novo sprite
  ColorSwatches.h/.cpp         cores primária/secundária
  MainWindow.h/.cpp            janela, menus, barra de ferramentas e de status
src/app/main.cpp               executável artlab
tests/                         um tst_*.cpp por unidade + CMakeLists.txt
```

---

### Task 1: Ambiente, esqueleto CMake e CI

**Files:**
- Create: `CMakeLists.txt`, `CMakePresets.json`, `.gitignore`, `src/core/CMakeLists.txt`, `src/ui/CMakeLists.txt`, `src/app/CMakeLists.txt`, `src/app/main.cpp`, `tests/CMakeLists.txt`, `tests/tst_smoke.cpp`, `.github/workflows/ci.yml`, `third_party/miniz/{miniz.c,miniz.h,LICENSE}`, `third_party/CMakeLists.txt`

**Interfaces:**
- Produces: alvos CMake `artlab_core` (STATIC, linka `Qt6::Core Qt6::Gui miniz`), `artlab_ui` (STATIC, linka `artlab_core Qt6::Widgets`), `artlab` (executável), `miniz` (STATIC). A função CMake `artlab_add_test(<nome> [UI])` em `tests/CMakeLists.txt` cria `tst_<nome>` a partir de `tst_<nome>.cpp`, linka `artlab_core` (e `artlab_ui` com `UI`) + `Qt6::Test` e registra com `add_test`.
- Produces: comandos `cmake --preset dev`, `cmake --build --preset dev`, `ctest --preset dev`.

- [ ] **Step 1: Instalar dependências do sistema e o Qt 6.8.3**

```bash
sudo apt-get install -y ninja-build libgl1-mesa-dev libegl1 libxkbcommon0 libfontconfig1 libdbus-1-3
pip install aqtinstall
python3 -m aqt install-qt linux desktop 6.8.3 linux_gcc_64 -O "$HOME/Qt"
export QT_ROOT="$HOME/Qt/6.8.3/gcc_64"
```
Expected: `$QT_ROOT/lib/cmake/Qt6/Qt6Config.cmake` existe.

- [ ] **Step 2: Colocar o miniz 3.0.2 em `third_party/miniz/`**

Baixe `miniz-3.0.2.zip` da página de releases do repositório richgel999/miniz e copie `miniz.c`, `miniz.h` e `LICENSE`. Em `third_party/CMakeLists.txt`, crie `add_library(miniz STATIC miniz/miniz.c)` com `target_include_directories(miniz PUBLIC miniz)`.

- [ ] **Step 3: Escrever `tests/tst_smoke.cpp` e o esqueleto CMake**

```cpp
class TstSmoke : public QObject { Q_OBJECT
private slots:
    void qtVersionIsAtLeast65() { QVERIFY(QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)); }
};
QTEST_MAIN(TstSmoke)
#include "tst_smoke.moc"
```
Raiz: `cmake_minimum_required(VERSION 3.25)`, `project(ArtLab VERSION 0.1.0 LANGUAGES C CXX)`, `CMAKE_CXX_STANDARD 20`, `CMAKE_AUTOMOC ON`, `find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Test)`, `enable_testing()`. Para `src/core` e `src/ui`, comece com `Placeholder.cpp` vazios, que serão substituídos na Task 2. `main.cpp` abre uma `QMainWindow` vazia com o título "ArtLab". Preset `dev`: gerador Ninja, `binaryDir` `build/dev`, `CMAKE_BUILD_TYPE=Debug`, `CMAKE_PREFIX_PATH=$env{QT_ROOT}`. O testPreset `dev` usa `output.outputOnFailure=true` e `environment.QT_QPA_PLATFORM=offscreen`. Ative `-Wall -Wextra` (GCC/Clang) e `/W4` (MSVC) nos alvos próprios, não no miniz.

- [ ] **Step 4: Compilar e rodar os testes**

Run: `cmake --preset dev && cmake --build --preset dev && ctest --preset dev`
Expected: `100% tests passed, 0 tests failed out of 1`

- [ ] **Step 5: Criar `.github/workflows/ci.yml`**

Dispara em `push` e `pull_request`. Matriz com `ubuntu-24.04` e `windows-2022`. Passos: checkout, `jurplel/install-qt-action@v4` (`version: 6.8.3`, `cache: true`), `ilammy/msvc-dev-cmd@v1` (só no Windows), `apt-get install ninja-build libgl1-mesa-dev libxkbcommon0` (só no Linux), `seanmiddleditch/gha-setup-ninja@v5` (só no Windows). Depois `cmake --preset dev`, `cmake --build --preset dev`, `ctest --preset dev`. Defina `QT_ROOT: ${{ env.QT_ROOT_DIR }}` no ambiente do job.

- [ ] **Step 6: Commit e push; conferir o CI**

```bash
git add -A && git commit -m "Project skeleton: CMake, Qt 6.8, miniz, smoke test, CI"
git push -u origin claude/loving-brahmagupta-gezpxk
```
Expected: `gh api repos/Hiagolim11/artlab/actions/runs?per_page=1 --jq '.workflow_runs[0].conclusion'` mostra `success` quando terminar.

---

### Task 2: Modelo do sprite e paleta

**Files:**
- Create: `src/core/Sprite.h/.cpp`, `src/core/Palette.h/.cpp`, `src/core/NewSprite.h/.cpp`
- Test: `tests/tst_sprite.cpp`

**Interfaces:**
- Produces:
```cpp
struct LayerInfo { QString name; bool visible = true; bool locked = false; int opacityPercent = 100; };
struct FrameInfo { int durationMs = 100; };
struct OnionSettings { int before = 1; int after = 1; int opacityPercent = 30; bool enabled = true; };

class Palette {
public:
    static Palette defaultPalette();          // as 32 cores abaixo, nessa ordem
    const QList<QRgb>& colors() const;  void setColors(QList<QRgb>);
};

class Sprite {
public:
    static constexpr int kMaxSize = 2048;
    static std::unique_ptr<Sprite> create(int width, int height); // nullptr fora de [1, 2048]; 1 camada "Camada 1", 1 quadro de 100 ms, paleta padrão
    int width() const; int height() const; QSize size() const;
    int layerCount() const; int frameCount() const;       // camada 0 = a de baixo
    LayerInfo& layer(int i); const LayerInfo& layer(int i) const;
    FrameInfo& frame(int i); const FrameInfo& frame(int i) const;
    int addLayer(const QString& name);                    // em cima; devolve o índice; cria cels nulas
    int addFrame(int durationMs = 100);                   // no fim; devolve o índice
    const QImage& cel(int layer, int frame) const;        // QImage nula = cel vazia
    QImage& ensureCel(int layer, int frame);              // cria ARGB32 transparente do tamanho do sprite se nula
    bool setCel(int layer, int frame, QImage image);      // aceita nula, ou size()==size() convertida para ARGB32; false caso contrário
    Palette& palette(); const Palette& palette() const;
    OnionSettings& onion(); const OnionSettings& onion() const;
};

struct NewSpriteOptions { int width = 32; int height = 32; std::optional<QRgb> background; };
std::unique_ptr<Sprite> createSprite(const NewSpriteOptions&); // fundo preenche a cel (0,0); nullptr se tamanho inválido
```
Paleta padrão (32): `#000000 #120c14 #2b2421 #4a3d35 #6b5a4e #8e7a69 #b8a48c #e8dcc6 #ffffff #3b1e12 #6e3519 #a65523 #d9822b #f2a43c #ffcf6b #ffe9a8 #2e0f15 #6e2a33 #b0202c #e0434f #ff8a8f #16241c #24402c #3d6b3f #6b9a52 #b4d27a #1c1f33 #2e3a5c #4f6a8f #8aa4c2 #352a45 #8f7aa8` (todas com alfa 255).

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void createRejectsInvalidSizes() {
    QVERIFY(!Sprite::create(0, 10)); QVERIFY(!Sprite::create(10, -1));
    QVERIFY(!Sprite::create(2049, 10)); QVERIFY(Sprite::create(2048, 1));
}
void newSpriteHasOneLayerOneFrame() {
    auto s = Sprite::create(16, 8);
    QCOMPARE(s->size(), QSize(16, 8)); QCOMPARE(s->layerCount(), 1); QCOMPARE(s->frameCount(), 1);
    QCOMPARE(s->layer(0).name, QStringLiteral("Camada 1")); QCOMPARE(s->frame(0).durationMs, 100);
    QVERIFY(s->cel(0, 0).isNull()); QCOMPARE(s->palette().colors().size(), 32);
    QCOMPARE(s->palette().colors().at(13), qRgba(0xf2, 0xa4, 0x3c, 255));
}
void ensureCelCreatesTransparentArgb32() {
    auto s = Sprite::create(4, 4); QImage& c = s->ensureCel(0, 0);
    QCOMPARE(c.format(), QImage::Format_ARGB32); QCOMPARE(c.size(), QSize(4, 4)); QCOMPARE(c.pixel(3, 3), 0u);
}
void addLayerAndFrameGrowCelGrid() {
    auto s = Sprite::create(4, 4);
    QCOMPARE(s->addLayer("Topo"), 1); QCOMPARE(s->addFrame(250), 1);
    QVERIFY(s->cel(1, 1).isNull()); QCOMPARE(s->frame(1).durationMs, 250);
}
void setCelRejectsWrongSize() { auto s = Sprite::create(4, 4); QVERIFY(!s->setCel(0, 0, QImage(5, 4, QImage::Format_ARGB32))); }
void createSpriteFillsBackground() {
    auto s = createSprite({8, 8, qRgba(10, 20, 30, 255)});
    QCOMPARE(s->cel(0, 0).pixel(7, 7), qRgba(10, 20, 30, 255));
    QVERIFY(createSprite({8, 8, std::nullopt})->cel(0, 0).isNull());
}
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `cmake --build --preset dev && ctest --preset dev -R sprite`
Expected: falha de compilação (`Sprite` não existe).

- [ ] **Step 3: Implementar `Palette`, `Sprite` e `createSprite` com as assinaturas acima**

Guarde as cels em `std::vector<std::vector<QImage>> cels_` indexado por `[camada][quadro]`. Índices fora do intervalo são erro de programação (`Q_ASSERT`).

- [ ] **Step 4: Rodar e ver passar**

Run: `cmake --build --preset dev && ctest --preset dev -R sprite`
Expected: PASS

- [ ] **Step 5: Commit** — `git commit -m "Core: Sprite, Palette and NewSprite model"`

---

### Task 3: Composição de quadro e linha de pixels

**Files:**
- Create: `src/core/Composite.h/.cpp`, `src/core/LineAlgorithms.h/.cpp`
- Test: `tests/tst_composite.cpp`, `tests/tst_line.cpp`

**Interfaces:**
- Consumes: `Sprite` (Task 2).
- Produces:
```cpp
QImage compositeFrame(const Sprite& sprite, int frame);   // ARGB32 do tamanho do sprite; camadas visíveis de baixo para cima, com opacidade; mesclagem normal
QList<QPoint> linePoints(QPoint a, QPoint b);             // Bresenham de todos os octantes, inclui as duas pontas
```

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_line.cpp
void horizontal() { QCOMPARE(linePoints({0,0},{3,0}), (QList<QPoint>{{0,0},{1,0},{2,0},{3,0}})); }
void diagonal()   { QCOMPARE(linePoints({0,0},{2,2}), (QList<QPoint>{{0,0},{1,1},{2,2}})); }
void twoToOne()   { QCOMPARE(linePoints({0,0},{3,1}), (QList<QPoint>{{0,0},{1,0},{2,1},{3,1}})); }
void singlePoint(){ QCOMPARE(linePoints({5,5},{5,5}), (QList<QPoint>{{5,5}})); }
void reversedIsContiguous() {
    auto p = linePoints({7,2},{-3,-1}); QCOMPARE(p.size(), 11); QCOMPARE(p.first(), QPoint(7,2)); QCOMPARE(p.last(), QPoint(-3,-1));
    for (int i = 1; i < p.size(); ++i) QVERIFY(qMax(qAbs(p[i].x()-p[i-1].x()), qAbs(p[i].y()-p[i-1].y())) == 1);
}
// tst_composite.cpp
void emptyFrameIsTransparent()  { auto s = Sprite::create(2,2); QCOMPARE(compositeFrame(*s,0).pixel(0,0), 0u); }
void hiddenLayerIsSkipped()     { /* camada 1 vermelha opaca, visible=false → pixel = cor da camada 0 */ }
void topLayerOpacityBlends() {
    auto s = Sprite::create(1,1); s->ensureCel(0,0).setPixel(0,0,qRgba(0,0,255,255));
    s->addLayer("B"); s->ensureCel(1,0).setPixel(0,0,qRgba(255,0,0,255)); s->layer(1).opacityPercent = 50;
    QRgb p = compositeFrame(*s,0).pixel(0,0);
    QVERIFY(qAbs(qRed(p)-128) <= 1); QVERIFY(qAbs(qBlue(p)-127) <= 1); QCOMPARE(qAlpha(p), 255);
}
```
Escreva o corpo de `hiddenLayerIsSkipped` com o mesmo padrão: cor da camada 0 = `qRgba(0,255,0,255)`, e o resultado esperado é exatamente essa cor.

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "line|composite"` → falha de compilação.

- [ ] **Step 3: Implementar.** `linePoints` usa a variante de erro inteiro `dx=|x1-x0|, dy=-|y1-y0|, err=dx+dy`, avançando x quando `2*err >= dy` e y quando `2*err <= dx`. Essa variante dá o resultado 2:1 do teste. `compositeFrame` usa `QPainter` sobre `Format_ARGB32_Premultiplied` com `setOpacity(opacityPercent/100.0)` e converte para `Format_ARGB32` no fim.

- [ ] **Step 4: Rodar e ver passar** — Expected: PASS.

- [ ] **Step 5: Commit** — `git commit -m "Core: frame compositing and pixel line algorithm"`

---

### Task 4: Documento, comando de pintura e traço

**Files:**
- Create: `src/core/Document.h/.cpp`, `src/core/PaintCommand.h/.cpp`, `src/core/StrokeSession.h/.cpp`
- Test: `tests/tst_document.cpp`, `tests/tst_stroke.cpp`

**Interfaces:**
- Consumes: `Sprite`, `linePoints` (Tasks 2–3).
- Produces:
```cpp
class Document : public QObject { Q_OBJECT
public:
    explicit Document(std::unique_ptr<Sprite> sprite, QObject* parent = nullptr);
    Sprite& sprite(); const Sprite& sprite() const;
    QUndoStack& undoStack();
    QString filePath() const; void setFilePath(const QString&);
    QString displayName() const;          // nome do arquivo, ou tr("Sem título")
    bool isModified() const;              // !undoStack().isClean()
    void markSaved();                     // undoStack().setClean()
    void notifyPixelsChanged(int layer, int frame, const QRect& rect);   // emite pixelsChanged
signals:
    void pixelsChanged(int layer, int frame, const QRect& rect);
    void modifiedChanged(bool modified);
};

class PaintCommand : public QUndoCommand {  // texto: tr("Pintar") ou tr("Apagar")
public:
    PaintCommand(Document* doc, int layer, int frame, const QRect& rect, QImage before, QImage after, const QString& text);
    void undo() override;  void redo() override;   // copia before/after para a cel em rect e chama notifyPixelsChanged
};

class StrokeSession {
public:
    enum class Mode { Paint, Erase };
    StrokeSession(Document& doc, int layer, int frame, QRgb color, Mode mode);
    bool isActive() const;          // false se a camada está bloqueada ou invisível, ou se os índices são inválidos
    void addPoint(QPoint pixel);    // desenha linePoints(último, pixel) com 1 px; pontos fora do sprite são ignorados; avisa pixelsChanged
    bool finish();                  // se algo mudou, empilha UM PaintCommand com o retângulo alterado; devolve se empilhou
};
```
O traço pinta direto na cel enquanto acontece, para o desenho aparecer na hora. `finish()` guarda a cópia "antes", tirada no primeiro ponto (cel inteira), recortada ao retângulo alterado. Empilhar chama `redo()`, que regrava o mesmo conteúdo, então não muda nada.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_stroke.cpp  (helper: auto doc = makeDoc(8, 8);)
void strokeIsOneUndoStep() {
    StrokeSession s(*doc, 0, 0, qRgba(255,0,0,255), StrokeSession::Mode::Paint);
    s.addPoint({0,0}); s.addPoint({3,0}); QVERIFY(s.finish());
    QCOMPARE(doc->undoStack().count(), 1);
    QCOMPARE(doc->sprite().cel(0,0).pixel(2,0), qRgba(255,0,0,255));
    doc->undoStack().undo(); QCOMPARE(doc->sprite().cel(0,0).pixel(2,0), 0u);
    doc->undoStack().redo(); QCOMPARE(doc->sprite().cel(0,0).pixel(2,0), qRgba(255,0,0,255));
}
void commandStoresOnlyDirtyRect() { /* traço de (1,1) a (2,2) → static_cast<const PaintCommand*>(cmd)->rect() == QRect(1,1,2,2) */ }
void outOfBoundsPointsAreClipped() {
    StrokeSession s(*doc, 0, 0, qRgba(0,255,0,255), StrokeSession::Mode::Paint);
    s.addPoint({-5,-5}); s.addPoint({20,20}); QVERIFY(s.finish());
    QCOMPARE(doc->sprite().cel(0,0).pixel(7,7), qRgba(0,255,0,255));
    doc->undoStack().undo(); QCOMPARE(doc->sprite().cel(0,0).pixel(7,7), 0u);
}
void eraseMakesTransparent() { /* pinta (4,4), depois Erase em (4,4) → pixel 0; 2 passos na pilha */ }
void lockedOrHiddenLayerIsInactive() {
    doc->sprite().layer(0).locked = true;
    StrokeSession s(*doc, 0, 0, qRgba(1,2,3,255), StrokeSession::Mode::Paint);
    QVERIFY(!s.isActive()); s.addPoint({1,1}); QVERIFY(!s.finish()); QCOMPARE(doc->undoStack().count(), 0);
}
void emptyStrokePushesNothing() { /* só finish() sem pontos → false, count 0 */ }
// tst_document.cpp
void modifiedFollowsCleanState() {
    QVERIFY(!doc->isModified()); /* traço */ QVERIFY(doc->isModified());
    doc->markSaved(); QVERIFY(!doc->isModified());
    doc->undoStack().undo(); QVERIFY(doc->isModified());
    doc->undoStack().redo(); QVERIFY(!doc->isModified());
}
void displayNameDefaultsToSemTitulo() { QCOMPARE(doc->displayName(), QStringLiteral("Sem título")); doc->setFilePath("/x/heroi.pxa"); QCOMPARE(doc->displayName(), QStringLiteral("heroi.pxa")); }
void pixelsChangedIsEmittedOnUndo() { /* QSignalSpy em pixelsChanged; após undo, count >= 1 e o rect do último sinal contém o pixel pintado */ }
```
`PaintCommand` expõe `QRect rect() const` para o teste.

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "stroke|document"` → falha de compilação.

- [ ] **Step 3: Implementar `Document`, `PaintCommand` e `StrokeSession` com as assinaturas acima.** Ligue `QUndoStack::cleanChanged` a `modifiedChanged(!clean)`.

- [ ] **Step 4: Rodar e ver passar** — Expected: PASS.

- [ ] **Step 5: Commit** — `git commit -m "Core: Document, PaintCommand and StrokeSession with undo"`

---

### Task 5: Formato `.pxa`

**Files:**
- Create: `src/core/PxaFormat.h/.cpp`
- Test: `tests/tst_pxa.cpp`

**Interfaces:**
- Consumes: `Sprite` (Task 2), miniz (Task 1).
- Produces:
```cpp
constexpr int kPxaVersion = 1;
bool savePxa(const Sprite& sprite, const QString& path, QString* error);          // QSaveFile; false + mensagem em pt-BR em caso de falha
std::unique_ptr<Sprite> loadPxa(const QString& path, QString* error);           // nullptr + mensagem em caso de falha
```
`project.json` (UTF-8, versão 1):
```json
{ "format": "artlab-pxa", "version": 1, "width": 32, "height": 32,
  "palette": ["#rrggbbaa", ...],
  "layers": [ { "name": "Camada 1", "visible": true, "locked": false, "opacity": 100 } ],
  "frames": [ { "duration": 100 } ],
  "onion":  { "enabled": true, "before": 1, "after": 1, "opacity": 30 },
  "cels":   [ { "layer": 0, "frame": 0, "file": "cels/0_0.png" } ] }
```
Só as cels não nulas vão para o zip, como PNG RGBA. Para escrever, monte o zip na memória com o miniz (`mz_zip_writer_init_heap` → `mz_zip_writer_add_mem` → `mz_zip_writer_finalize_heap_archive`) e grave os bytes com `QSaveFile::commit()`. Para ler, use `mz_zip_reader_init_mem`.

Mensagens de erro (exatas, via `tr`): `"Não foi possível abrir o arquivo."`, `"O arquivo está corrompido ou não é um projeto do ArtLab."`, `"Este arquivo foi criado por uma versão mais nova do ArtLab (formato %1)."`, `"Não foi possível salvar o arquivo."`

- [ ] **Step 1: Escrever os testes que falham** (use `QTemporaryDir`)

```cpp
void roundTripPreservesEverything() {
    auto s = Sprite::create(5, 3); s->addLayer("Brilho"); s->addFrame(250);
    s->layer(1).visible = false; s->layer(1).locked = true; s->layer(1).opacityPercent = 40;
    s->ensureCel(1, 1).setPixel(4, 2, qRgba(1, 2, 3, 77));
    s->onion() = {2, 0, 55, false};
    QString err; QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
    auto r = loadPxa(path, &err); QVERIFY2(r, qPrintable(err));
    QCOMPARE(r->size(), QSize(5, 3)); QCOMPARE(r->layerCount(), 2); QCOMPARE(r->frameCount(), 2);
    QCOMPARE(r->layer(1).name, QStringLiteral("Brilho")); QVERIFY(!r->layer(1).visible); QVERIFY(r->layer(1).locked);
    QCOMPARE(r->layer(1).opacityPercent, 40); QCOMPARE(r->frame(1).durationMs, 250);
    QCOMPARE(r->cel(1, 1).pixel(4, 2), qRgba(1, 2, 3, 77)); QVERIFY(r->cel(0, 0).isNull());
    QCOMPARE(r->palette().colors(), s->palette().colors());
    QCOMPARE(r->onion().before, 2); QCOMPARE(r->onion().opacityPercent, 55); QVERIFY(!r->onion().enabled);
}
void garbageFileFailsCleanly()  { /* grava "nao sou zip" → loadPxa nullptr, err == "O arquivo está corrompido ou não é um projeto do ArtLab." */ }
void zipWithoutProjectJsonFails() { /* zip válido só com "x.txt" → mesma mensagem */ }
void truncatedFileFails()       { /* salva um projeto válido, corta os bytes pela metade → nullptr, mesma mensagem */ }
void newerVersionIsRejected()   { /* project.json com "version": 999 → err contém "versão mais nova" e "999" */ }
void invalidDimensionsAreRejected() { /* "width": 0 → mensagem de corrompido */ }
void missingFileFails()         { /* caminho inexistente → "Não foi possível abrir o arquivo." */ }
void saveIntoMissingDirFails()  { /* dir/naoexiste/a.pxa → false, "Não foi possível salvar o arquivo.", nada criado */ }
void failedSaveKeepsOldFile()   { /* salva A em path; depois salva em path + "/" (um caminho que é pasta) → false; loadPxa(path) ainda abre A */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R pxa` → falha de compilação.

- [ ] **Step 3: Implementar `savePxa` e `loadPxa`.** Valide `format`, `version` (> `kPxaVersion` dá o erro de versão), dimensões (1–2048), contagens de camadas e quadros (≥ 1), índices das cels e o tamanho de cada PNG. Qualquer falha devolve a mensagem de corrompido.

- [ ] **Step 4: Rodar e ver passar** — Expected: PASS.

- [ ] **Step 5: Commit** — `git commit -m "Core: .pxa project format with safe save and validation"`

---

### Task 6: Transformação da vista (zoom e pan)

**Files:**
- Create: `src/core/ViewTransform.h/.cpp`
- Test: `tests/tst_viewtransform.cpp`

**Interfaces:**
- Produces:
```cpp
class ViewTransform {
public:
    static constexpr std::array<int, 12> kZoomSteps{1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64};
    int zoom() const;  QPointF offset() const;                  // offset = posição na tela do canto do pixel (0,0)
    void setZoom(int z);  void setOffset(QPointF o);            // setZoom limita a [1, 64]
    QPoint widgetToPixel(QPointF w) const;                      // floor((w - offset) / zoom), também para negativos
    QRectF pixelRectToWidget(const QRect& px) const;
    void zoomAt(QPointF anchor, int newZoom);                   // o pixel sob anchor continua sob anchor
    int stepZoom(int direction) const;                          // próximo (+1) ou anterior (-1) em kZoomSteps; fica no limite
    void fit(QSize sprite, QSize widget);                       // maior passo em que o sprite cabe com 16 px de margem (mínimo 1), centralizado
    void center(QSize sprite, QSize widget);                    // mantém o zoom e centraliza
};
```

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void widgetToPixelFloorsNegatives() { ViewTransform v; v.setZoom(8); v.setOffset({100,100});
    QCOMPARE(v.widgetToPixel({100,100}), QPoint(0,0)); QCOMPARE(v.widgetToPixel({107.9,115}), QPoint(0,1));
    QCOMPARE(v.widgetToPixel({99.5,100}), QPoint(-1,0)); }
void zoomAtKeepsAnchorPixel() { ViewTransform v; v.setZoom(4); v.setOffset({10,20});
    QPointF a{57,83}; QPoint before = v.widgetToPixel(a); v.zoomAt(a, 16); QCOMPARE(v.widgetToPixel(a), before); QCOMPARE(v.zoom(), 16); }
void zoomIsClamped() { ViewTransform v; v.setZoom(100); QCOMPARE(v.zoom(), 64); v.setZoom(0); QCOMPARE(v.zoom(), 1); }
void stepZoomWalksSteps() { ViewTransform v; v.setZoom(8); QCOMPARE(v.stepZoom(+1), 12); QCOMPARE(v.stepZoom(-1), 6);
    v.setZoom(64); QCOMPARE(v.stepZoom(+1), 64); v.setZoom(5); QCOMPARE(v.stepZoom(+1), 6); QCOMPARE(v.stepZoom(-1), 4); }
void fitPicksLargestStepThatFits() { ViewTransform v; v.fit({32,32}, {800,600}); QCOMPARE(v.zoom(), 16);
    QCOMPARE(v.offset(), QPointF((800-512)/2.0, (600-512)/2.0)); v.fit({2048,2048}, {800,600}); QCOMPARE(v.zoom(), 1); }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R viewtransform`.
- [ ] **Step 3: Implementar com as assinaturas acima.**
- [ ] **Step 4: Rodar e ver passar** — Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "Core: ViewTransform for integer zoom and pan"`

---

### Task 7: Widget do canvas

**Files:**
- Create: `src/ui/CanvasView.h/.cpp`
- Test: `tests/tst_canvasview.cpp` (registrado com `UI`)

**Interfaces:**
- Consumes: `Document`, `StrokeSession`, `compositeFrame`, `ViewTransform`.
- Produces:
```cpp
enum class Tool { Pencil, Eraser };
class CanvasView : public QWidget { Q_OBJECT
public:
    explicit CanvasView(QWidget* parent = nullptr);
    void setDocument(Document* doc);          // nullptr permitido; reseta e aplica fit()
    void setTool(Tool t);  Tool tool() const;
    void setColors(QRgb primary, QRgb secondary);
    void setCurrentLayer(int l);  void setCurrentFrame(int f);   // padrão 0, 0
    void setGridVisible(bool on);  bool gridVisible() const;     // padrão true
    ViewTransform& view();
public slots:
    void zoomToFit();  void zoomTo100();  void zoomIn();  void zoomOut();
signals:
    void hoverPixelChanged(QPoint pixel, bool insideSprite);
    void zoomChanged(int zoom);
};
```
Desenho em `paintEvent`: fundo do widget cinza-escuro `#202020`, xadrez de 8×8 px na tela (`#46424c`/`#3c3842`) só dentro do retângulo do sprite, composição do quadro atual com `drawImage` sem suavização (`QPainter::SmoothPixmapTransform` desligado), grade de 1 px `rgba(0,0,0,70)` quando o zoom é ≥ 8 e a grade está ligada, e contorno branco + preto no pixel sob o cursor. Guarde a composição em cache e invalide só em `pixelsChanged`. Repinte só a área alterada.
Entrada: esquerdo = primária, direito = secundária; Borracha apaga com qualquer um dos dois. Roda do mouse = `zoomAt(cursor, stepZoom(±1))`. Botão do meio arrastando, ou Espaço segurado + esquerdo arrastando, faz pan e não desenha. Eventos de mesa digitalizadora (`QTabletEvent` press/move/release) seguem o mesmo caminho do mouse com o botão esquerdo. Soltar o botão fora do widget termina o traço normalmente.

- [ ] **Step 1: Escrever os testes que falham** (widget 400×400, documento 16×16, `fit()` dá zoom 16, sprite em offset (72,72))

```cpp
void leftDragPaintsPrimary()   { /* QTest::mousePress/mouseMove/mouseRelease de pixel (1,1) a (4,1) → pixels (1..4,1) == primária; undoStack.count()==1 */ }
void rightClickPaintsSecondary(){ /* clique direito em (2,2) → secundária */ }
void eraserClears()            { /* pinta (3,3), setTool(Eraser), clique → 0 */ }
void wheelZoomsAtCursor()      { /* QWheelEvent angleDelta (0,120) no centro → zoom()==24, e o pixel sob o cursor é o mesmo de antes */ }
void middleDragPansWithoutPainting() { /* arrasta 30 px com o botão do meio → offset mudou 30 px; undoStack.count()==0 */ }
void tabletStrokePaints()      { /* envia QTabletEvent TabletPress/Move/Release via QCoreApplication::sendEvent → pixel pintado, 1 passo na pilha */ }
void lockedLayerIgnoresInput() { /* layer(0).locked = true; arrasta → nenhuma mudança, count 0 */ }
void hoverSignalReportsPixel() { /* QSignalSpy(hoverPixelChanged); mouseMove para o centro do pixel (5,6) → último sinal (QPoint(5,6), true) */ }
```
Converta pixel → tela com `view().pixelRectToWidget(QRect(p,QSize(1,1))).center()`.

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R canvasview`.
- [ ] **Step 3: Implementar `CanvasView`.**
- [ ] **Step 4: Rodar e ver passar** — Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "UI: CanvasView with nearest-neighbour rendering, pencil/eraser, zoom/pan, tablet input"`

---

### Task 8: Janela principal, Novo sprite, cores e arquivos

**Files:**
- Create: `src/ui/NewSpriteDialog.h/.cpp`, `src/ui/ColorSwatches.h/.cpp`, `src/ui/MainWindow.h/.cpp`
- Modify: `src/app/main.cpp` (abre `MainWindow` com um sprite novo de 32×32 transparente; `app.setApplicationName("ArtLab")`, `setOrganizationName("ArtLab")`; estilo `Fusion`)
- Test: `tests/tst_newspritedialog.cpp`, `tests/tst_mainwindow.cpp` (ambos `UI`)

**Interfaces:**
- Consumes: tudo das Tasks 2–7.
- Produces:
```cpp
class NewSpriteDialog : public QDialog { Q_OBJECT
public:
    explicit NewSpriteDialog(QWidget* parent = nullptr);   // padrão 32×32, transparente
    NewSpriteOptions options() const;
    void setPreset(int size);                              // botões 16, 32, 48, 64, 128, 256 → largura = altura = size
};  // spinboxes 1–2048; "Fundo": Transparente | Cor (botão de cor, padrão #000000)

class ColorSwatches : public QWidget { Q_OBJECT
public:
    QRgb primary() const;  QRgb secondary() const;          // padrão #f2a43c e #000000
    void setPrimary(QRgb);  void setSecondary(QRgb);  void swap();
signals:
    void colorsChanged(QRgb primary, QRgb secondary);
};  // clicar num quadrado abre QColorDialog com ShowAlphaChannel

class MainWindow : public QMainWindow { Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    Document* document() const;  CanvasView* canvas() const;  ColorSwatches* swatches() const;
    void setDocument(std::unique_ptr<Document> doc);
    bool openFile(const QString& path);          // pergunta sobre alterações antes; em erro mostra a mensagem do loadPxa e mantém o documento atual
    bool saveTo(const QString& path);            // savePxa + setFilePath + markSaved; em erro mostra a mensagem
    bool newSprite(const NewSpriteOptions& o);   // pergunta sobre alterações antes
    // Ganchos para teste (padrão = diálogos reais):
    std::function<QMessageBox::StandardButton(const QString& docName)> askSaveChanges;   // Save | Discard | Cancel
    std::function<void(const QString& message)> showError;
protected:
    void closeEvent(QCloseEvent*) override;      // pergunta sobre alterações
};
```
Menus (texto exato): **Arquivo** (Novo…, Abrir…, Salvar, Salvar como…, Sair), **Editar** (Desfazer, Refazer, com as ações de `QUndoStack::createUndoAction/createRedoAction`), **Ver** (Ajustar à janela, 100%, Grade de pixel [marcável, ligada]). Barra de ferramentas com Lápis (B) e Borracha (E) exclusivos, mais o `ColorSwatches`. X troca as cores. Barra de status: `"<L>×<A> px"`, `"Zoom <N>%"` (zoom×100), `"x <X>, y <Y>"` (vazio fora do sprite). Título da janela: `"<displayName>[*] — ArtLab"`, com `setWindowModified(document->isModified())`. Pergunta de alterações: `tr("Salvar alterações em \"%1\"?")`. Escolher "Salvar" num documento sem caminho abre "Salvar como". Filtro de arquivos: `tr("Projeto ArtLab (*.pxa)")`. "Salvar como" acrescenta `.pxa` se faltar.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_newspritedialog.cpp
void defaults()            { NewSpriteDialog d; auto o = d.options(); QCOMPARE(o.width, 32); QCOMPARE(o.height, 32); QVERIFY(!o.background); }
void presetSetsSquare()    { NewSpriteDialog d; d.setPreset(128); QCOMPARE(d.options().width, 128); QCOMPARE(d.options().height, 128); }
void spinBoxesLimitRange() { /* findChildren<QSpinBox*>() → minimum()==1, maximum()==2048 nas duas */ }
// tst_mainwindow.cpp
void titleShowsModified()  { /* traço via StrokeSession → isWindowModified()==true; windowTitle() == "Sem título[*] — ArtLab" */ }
void saveThenOpenRoundTrip(){ /* saveTo(tmp/a.pxa) → true, !isWindowModified, título "a.pxa[*] — ArtLab"; openFile(tmp/a.pxa) → true */ }
void openCorruptKeepsCurrentDoc() { /* showError captura a mensagem; openFile(lixo) → false; document() é o mesmo ponteiro; mensagem == texto de corrompido */ }
void cancelKeepsUnsavedDoc() { /* modificado; askSaveChanges → Cancel; newSprite({16,16}) → false; tamanho ainda 32×32 */ }
void discardReplacesDoc()  { /* askSaveChanges → Discard; newSprite({16,16}) → true; tamanho 16×16 */ }
void closeAsksWhenModified(){ /* modificado; askSaveChanges → Cancel; close() → false (QCloseEvent ignorado); gancho chamado 1 vez com "Sem título" */ }
void closeWithoutChangesDoesNotAsk() { /* não modificado; close() → true; gancho chamado 0 vezes */ }
void swapColorsWithX()     { /* QTest::keyClick(window, Qt::Key_X) → primary()==#000000 e secondary()==#f2a43c */ }
void toolShortcuts()       { /* keyClick E → canvas()->tool()==Eraser; keyClick B → Pencil */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "newspritedialog|mainwindow"`.
- [ ] **Step 3: Implementar `NewSpriteDialog`, `ColorSwatches` e `MainWindow`, e atualizar `main.cpp`.**
- [ ] **Step 4: Rodar todos os testes** — Run: `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Ver o programa rodando:** `timeout 3 env QT_QPA_PLATFORM=offscreen ./build/dev/src/app/artlab; echo $?` → `124` (abriu e ficou aberto, sem travar). Em `tst_mainwindow`, inclua o teste `screenshot()`, que só roda com a variável `ARTLAB_SCREENSHOT` definida: abre a janela 1280×800 com um traço desenhado e salva `window.grab()` nesse caminho. Rode `ARTLAB_SCREENSHOT=/tmp/artlab.png ctest --preset dev -R mainwindow`, abra a imagem e confira: xadrez, grade, traço nítido e sem borrão, menus Arquivo/Editar/Ver em português e barra de status.
- [ ] **Step 6: Commit e push; conferir o CI** — `git commit -m "UI: MainWindow, New Sprite dialog, colour swatches, open/save with unsaved-changes prompts"`, depois `git push` e espere `success` no `gh api …/actions/runs`.

---

## Fora desta fase (vai para as próximas)

Seleção, balde, formas, espelhamento, pixel-perfect, tamanho do pincel, painéis Paleta, Camadas e Pincel (fase 2). Timeline, onion skin e prévia (fase 3). Importar, exportar, autosave e recentes (fase 4). Temas, efeitos e fontes (fase 5). Pacotes e instaladores (fase 6). Esta fase já salva `onion`, opacidade de camada e várias camadas e quadros no `.pxa`, para o formato não mudar depois.
