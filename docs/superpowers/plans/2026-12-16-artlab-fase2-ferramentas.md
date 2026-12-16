# ArtLab — Fase 2: Ferramentas e edição — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Todas as ferramentas de desenho e edição do spec (pincel com tamanho e ponta, pixel-perfect, espelhamento, balde, linha, retângulo, elipse, seleção, mover, área de transferência, conta-gotas e transformações) e os painéis Paleta, Camadas e Pincel em docks, com o layout salvo entre sessões.

**Architecture:** Segue a fase 1. Algoritmos e operações novas ficam em `artlab_core`, testáveis sem janela. Cada operação que muda o documento é **um** passo de desfazer: pixels usam o `PaintCommand` da fase 1 (só o dirty rect), e camadas e paleta usam comandos com instantâneos (`QImage` tem compartilhamento implícito, então guardar a lista de camadas custa só as cels que mudaram). O `CanvasView` ganha as ferramentas novas e despacha cada uma para uma "sessão" do core. A `MainWindow` ganha docks, menus e a barra de ferramentas vertical.

**Tech Stack:** C++20, Qt 6.8.3 (Widgets, Test), CMake + Ninja, GitHub Actions. Nenhuma dependência nova.

**Spec:** `docs/superpowers/specs/2026-12-16-artlab-design.md` (seções 5, 5.2, 5.3, 5.4, 5.5, 5.7, 6 e 8). Base: fase 1 no `main` (`docs/superpowers/plans/2026-12-16-artlab-fase1-fundacao.md`).

## Global Constraints

- Tudo das Global Constraints da fase 1 continua valendo: C++20, Qt 6 Widgets ≥ 6.5, sprite 1–2048, só RGBA (`Format_ARGB32`), vizinho mais próximo, zoom inteiro 1×–64×, `artlab_core` sem QtWidgets, texto em pt-BR por `tr()`, botão esquerdo = primária e direito = secundária, não copiar nome/ícones/visual do Aseprite.
- Cada traço ou operação é **um** passo de desfazer. Operações que não mudam nada não entram no histórico.
- Pincel: tamanho **1–32**, ponta **quadrada ou redonda**. Pixel-perfect só no Lápis com tamanho 1.
- Balde: **contíguo (vizinhança 4) ou global**, tolerância **0–100**.
- Linha com Shift trava em **0°, 45°, 90° e 2:1** (≈26,57° e ≈63,43°). Retângulo/Elipse com Shift = quadrado/círculo.
- Espelhamento horizontal e/ou vertical com eixo ajustável, para **lápis, borracha e formas** (não para balde nem seleção).
- Camadas: adicionar, duplicar, apagar, renomear, reordenar (arrastar), visibilidade, bloqueio, opacidade 0–100%, mesclar com a de baixo. A camada 0 é a de baixo. Sempre existe ao menos uma.
- Paleta: adicionar, remover, reordenar e editar cores (seletor RGBA + hex). No máximo **256** cores.
- Atalhos novos: Balde **G**, Linha **L**, Retângulo **U**, Elipse **Shift+U**, Seleção retangular **M**, Mover **V**, Conta-gotas **I** (e **Alt** segurado nas ferramentas de desenho), Recortar **Ctrl+X**, Copiar **Ctrl+C**, Colar **Ctrl+V**, Apagar seleção **Delete**, Selecionar tudo **Ctrl+A**, Desmarcar **Ctrl+D**, Espelhar horizontal **Shift+H**, Espelhar vertical **Shift+V**, confirmar conteúdo solto **Enter**, cancelar **Esc**. Os atalhos da fase 1 continuam.
- Docks movíveis, soltáveis e fecháveis; geometria e estado da janela salvos em `QSettings` (organização "ArtLab", aplicativo "ArtLab") ao fechar e restaurados ao abrir.
- Desempenho (spec 6): desenhar num sprite 256×256 com 20 camadas sem atraso perceptível — o canvas recompõe só a área alterada.

## Review Focus

1. **Conteúdo solto (colado ou movido) ainda não confirmado** quando o usuário desfaz, salva, fecha, troca de camada ou de ferramenta: nada se perde e nada fica pela metade. Ctrl+Z com conteúdo solto cancela o solto; salvar, fechar e trocar de camada/ferramenta confirmam antes. → testes em Task 7 e Task 10.
2. **Camada travada ou oculta:** balde, formas, mover, colar, recortar, apagar, espelhar e girar não mudam nada e não criam passo no histórico. → testes em Tasks 3, 4 e 5.
3. **Bordas do sprite:** pincel grande na borda, forma com canto fora do sprite, colar imagem maior que o sprite e girar uma seleção não quadrada encostada na borda recortam sem travar, e desfazer restaura tudo. → testes em Tasks 2, 3 e 5.
4. **Operações de camada que deixariam o documento inválido** (apagar a única camada, mesclar a camada 0, mover para fora da faixa) são recusadas; desfazer qualquer operação de camada devolve exatamente o estado anterior, com todas as cels. → testes em Task 6.
5. **Balde numa área enorme** (2048×2048 contínua) termina sem recursão e em menos de 1 s. → teste em Task 4.

---

## Estrutura de arquivos

```
src/core/
  Brush.h/.cpp            BrushShape, BrushOptions, brushFootprint, stampPixels
  Symmetry.h/.cpp         SymmetryOptions, symmetricPixels
  PixelPerfect.h/.cpp     PixelPerfectFilter
  StrokeSession.h/.cpp    (modificado) StrokeOptions: pincel + simetria + pixel-perfect
  ShapeAlgorithms.h/.cpp  rectFromCorners, rectanglePoints, ellipsePoints, constrainLineEnd, constrainSquare
  ShapeSession.h/.cpp     prévia e confirmação de linha/retângulo/elipse
  FloodFill.h/.cpp        colorsMatch, floodFill, fillAt
  Composite.h/.cpp        (modificado) compositeRegion, colorAt
  Document.h/.cpp         (modificado) seleção, layersChanged, paletteChanged
  SelectionCommand.h/.cpp comando de seleção (filho de comandos compostos)
  RegionOps.h/.cpp        copiar, apagar, recortar, espelhar, girar (seleção ou camada)
  FloatingSelection.h/.cpp conteúdo solto: levantar/colar, mover, confirmar, cancelar
  Sprite.h/.cpp           (modificado) LayerData, layersSnapshot, restoreLayers
  LayerOps.h/.cpp         operações de camada com desfazer
  PaletteOps.h/.cpp       setPaletteColors com desfazer
src/ui/
  ToolOptions.h           opções das ferramentas (estado da UI)
  CanvasView.h/.cpp       (modificado) todas as ferramentas, sobreposições, conteúdo solto
  PalettePanel.h/.cpp     painel Paleta
  ToolOptionsPanel.h/.cpp painel Pincel
  LayersPanel.h/.cpp      painel Camadas
  MainWindow.h/.cpp       (modificado) docks, menus, barra de ferramentas vertical, layout salvo
tests/
  tst_brush.cpp tst_pixelperfect.cpp tst_shapes.cpp tst_fill.cpp tst_selection.cpp
  tst_layerops.cpp tst_paletteops.cpp tst_palettepanel.cpp tst_tooloptionspanel.cpp tst_layerspanel.cpp
  (modificados) tst_stroke.cpp tst_composite.cpp tst_canvasview.cpp tst_mainwindow.cpp
```

Todo arquivo `.cpp` novo entra na lista do `CMakeLists.txt` da sua biblioteca, e todo teste novo ganha `artlab_add_test(<nome>)` (ou `artlab_add_test(<nome> UI)` para widgets) em `tests/CMakeLists.txt`.

---

### Task 1: Pincel, simetria e pixel-perfect (algoritmos)

**Files:**
- Create: `src/core/Brush.h/.cpp`, `src/core/Symmetry.h/.cpp`, `src/core/PixelPerfect.h/.cpp`
- Test: `tests/tst_brush.cpp`, `tests/tst_pixelperfect.cpp`

**Interfaces:**
- Produces:
```cpp
// Brush.h
enum class BrushShape { Square, Round };
constexpr int kMaxBrushSize = 32;
struct BrushOptions { int size = 1; BrushShape shape = BrushShape::Square; bool pixelPerfect = false; };
QList<QPoint> brushFootprint(int size, BrushShape shape);   // deslocamentos em relação ao pixel central; size limitado a 1–32
// Pinta o pincel em cada centro e nas cópias espelhadas, recortado à imagem; pula pixels que já têm a cor.
// Devolve o retângulo dos pixels que mudaram (vazio se nenhum).
QRect stampPixels(QImage& image, const QList<QPoint>& centers, const BrushOptions& brush,
                  const SymmetryOptions& symmetry, QRgb color);
// Symmetry.h — horizontal = esquerda↔direita (eixo vertical em x = axisX2/2); vertical = cima↔baixo
// (eixo horizontal em y = axisY2/2). Eixos em meios-pixels; -1 = centro do sprite (largura/altura).
struct SymmetryOptions { bool horizontal = false; bool vertical = false; int axisX2 = -1; int axisY2 = -1; };
QList<QPoint> symmetricPixels(QPoint p, const SymmetryOptions& s, QSize sprite);   // p primeiro, sem repetidos
// PixelPerfect.h
class PixelPerfectFilter {
public:
    std::optional<QPoint> add(QPoint p);   // devolve o canto em "L" a desfazer, se o novo pixel formou um
    void reset();
};
```

Regras fixadas:
- **Pegada do pincel**, para tamanho `n`: os deslocamentos vão de `-(n-1)/2` até `n/2` (divisão inteira) em cada eixo. Quadrada = todos. Redonda = o pixel local `(i, j)`, `0 ≤ i, j < n`, entra se `(i + 0.5 - n/2.0)² + (j + 0.5 - n/2.0)² ≤ (n/2.0 - 0.25)²`.
- **Espelho** de um pixel: `x' = axisX2 - 1 - x`, `y' = axisY2 - 1 - y` (com `axisX2 = largura` e `axisY2 = altura` quando −1). Com as duas simetrias, são 4 pixels (sem repetidos).
- **Pixel-perfect:** o filtro guarda os dois últimos pixels mantidos, `a` e `b`. Um pixel igual a `b` é ignorado. Ao chegar `c`: se `|a.x−c.x| == 1 && |a.y−c.y| == 1` e `b` está alinhado com `a` (mesmo x ou mesmo y) e com `c`, então `b` é um canto: o filtro devolve `b` e passa a guardar `a, c`. Senão, guarda `b, c` e devolve nada.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_brush.cpp
void footprintSizeOne()        { QCOMPARE(brushFootprint(1, BrushShape::Square), QList<QPoint>{{0, 0}}); }
void squareThreeIsNine()       { auto f = brushFootprint(3, BrushShape::Square); QCOMPARE(f.size(), 9); QVERIFY(f.contains({-1, -1}) && f.contains({1, 1})); }
void evenSizeAnchorsAtTopLeftOfCenter() { auto f = brushFootprint(2, BrushShape::Square); QCOMPARE(QSet(f.begin(), f.end()), (QSet<QPoint>{{0,0},{1,0},{0,1},{1,1}})); }
void roundSizes()              { QCOMPARE(brushFootprint(3, BrushShape::Round).size(), 5);   // cruz
                                 QCOMPARE(brushFootprint(4, BrushShape::Round).size(), 12);
                                 QCOMPARE(brushFootprint(5, BrushShape::Round).size(), 21);
                                 QVERIFY(!brushFootprint(5, BrushShape::Round).contains({-2, -2})); }
void sizeIsClamped()           { QCOMPARE(brushFootprint(0, BrushShape::Square).size(), 1); QCOMPARE(brushFootprint(99, BrushShape::Square).size(), 32 * 32); }
void mirrorHorizontalAtCenter(){ SymmetryOptions s; s.horizontal = true; QCOMPARE(symmetricPixels({2, 5}, s, {16, 16}), (QList<QPoint>{{2, 5}, {13, 5}})); }
void mirrorBoth()              { SymmetryOptions s; s.horizontal = s.vertical = true; QCOMPARE(symmetricPixels({2, 5}, s, {16, 16}).size(), 4); QVERIFY(symmetricPixels({2, 5}, s, {16, 16}).contains({13, 10})); }
void axisOnPixelColumnHasNoDuplicate() { SymmetryOptions s; s.horizontal = true; s.axisX2 = 15; QCOMPARE(symmetricPixels({7, 0}, s, {16, 16}), QList<QPoint>{{7, 0}}); }
void stampClipsAtBorderAndReportsRect() { QImage img(8, 8, QImage::Format_ARGB32); img.fill(0);
                                 BrushOptions b; b.size = 3; QRect r = stampPixels(img, {{0, 0}}, b, {}, qRgba(255, 0, 0, 255));
                                 QCOMPARE(r, QRect(0, 0, 2, 2)); QCOMPARE(img.pixel(1, 1), qRgba(255, 0, 0, 255)); }
void stampSkipsSameColor()     { QImage img(4, 4, QImage::Format_ARGB32); img.fill(qRgba(255, 0, 0, 255));
                                 QVERIFY(stampPixels(img, {{1, 1}}, {}, {}, qRgba(255, 0, 0, 255)).isEmpty()); }
// tst_pixelperfect.cpp
void straightLineKeepsAll()    { PixelPerfectFilter f; QVERIFY(!f.add({0,0})); QVERIFY(!f.add({1,0})); QVERIFY(!f.add({2,0})); }
void lCornerIsRemoved()        { PixelPerfectFilter f; f.add({0,0}); f.add({1,0}); QCOMPARE(f.add({1,1}), std::optional<QPoint>(QPoint(1, 0))); }
void staircaseBecomesDiagonal(){ PixelPerfectFilter f; QList<QPoint> removed;
                                 for (QPoint p : {QPoint(0,0), QPoint(1,0), QPoint(1,1), QPoint(2,1), QPoint(2,2)}) if (auto r = f.add(p)) removed << *r;
                                 QCOMPARE(removed, (QList<QPoint>{{1, 0}, {2, 1}})); }
void repeatedPixelIgnored()    { PixelPerfectFilter f; f.add({0,0}); f.add({1,0}); QVERIFY(!f.add({1,0})); QCOMPARE(f.add({1,1}), std::optional<QPoint>(QPoint(1, 0))); }
void resetForgetsPath()        { PixelPerfectFilter f; f.add({0,0}); f.add({1,0}); f.reset(); f.add({5,5}); QVERIFY(!f.add({6,6})); }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "brush|pixelperfect"` → Expected: falha de compilação (headers não existem).
- [ ] **Step 3: Implementar `Brush`, `Symmetry` e `PixelPerfectFilter`** com as regras acima.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev -R "brush|pixelperfect"` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "Core: brush footprints, symmetry and pixel-perfect filter"`

---

### Task 2: Traço com pincel, simetria e pixel-perfect

**Files:**
- Modify: `src/core/StrokeSession.h/.cpp`
- Test: `tests/tst_stroke.cpp` (novos casos; os antigos continuam passando sem mudança)

**Interfaces:**
- Consumes: Task 1 (`BrushOptions`, `SymmetryOptions`, `stampPixels`, `PixelPerfectFilter`, `symmetricPixels`).
- Produces:
```cpp
struct StrokeOptions { BrushOptions brush; SymmetryOptions symmetry; };
StrokeSession(Document& doc, int layer, int frame, QRgb color, Mode mode, const StrokeOptions& options = {});
```
Cada ponto da linha interpolada é carimbado com `stampPixels`. Pixel-perfect vale só com `mode == Paint`, `brush.pixelPerfect` e `brush.size == 1`: quando o filtro devolve um canto, o pixel do canto e suas cópias espelhadas voltam ao valor de `before_` (a cel no início do traço) e a área é notificada. O traço continua sendo **um** `PaintCommand`.

- [ ] **Step 1: Escrever os testes que falham** (sprite 16×16, vermelho `qRgba(255,0,0,255)`)

```cpp
void brushSize3PaintsSquare()      { /* size 3 quadrada, addPoint (5,5) → (4..6, 4..6) vermelhos, (3,5) e (7,5) transparentes; 1 passo */ }
void roundBrush4PaintsTwelve()     { /* size 4 redonda em (8,8) → exatamente 12 pixels pintados */ }
void bigBrushAtBorderClips()       { /* size 5 em (0,0) → (0..2, 0..2) pintados, sem travar; undo deixa a cel toda transparente */ }
void symmetryMirrorsStroke()       { /* horizontal, addPoint (2,3) → (2,3) e (13,3) pintados; undo limpa os dois */ }
void symmetryAppliesToEraser()     { /* cel cheia; borracha com simetria horizontal em (2,3) → (2,3) e (13,3) transparentes */ }
void pixelPerfectRemovesLCorner()  { /* pixelPerfect, size 1: (1,1),(2,1),(2,2) → (1,1) e (2,2) vermelhos, (2,1) transparente; 1 passo */ }
void pixelPerfectRestoresUnderlyingPixel() { /* (2,1) azul antes do traço; mesmo caminho em vermelho → (2,1) continua azul */ }
void pixelPerfectIgnoredForBigBrushAndEraser() { /* size 2 + pixelPerfect → o canto continua pintado; borracha + pixelPerfect → o canto é apagado normalmente */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R stroke` → Expected: falha de compilação (`StrokeOptions` não existe).
- [ ] **Step 3: Implementar** as mudanças em `StrokeSession`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: strokes with brush size/tip, symmetry and pixel-perfect"`

---

### Task 3: Linha, retângulo e elipse

**Files:**
- Create: `src/core/ShapeAlgorithms.h/.cpp`, `src/core/ShapeSession.h/.cpp`
- Test: `tests/tst_shapes.cpp`

**Interfaces:**
- Consumes: Task 1 e Task 2 (`StrokeOptions`, `stampPixels`), fase 1 (`linePoints`, `PaintCommand`).
- Produces:
```cpp
// ShapeAlgorithms.h
QRect rectFromCorners(QPoint a, QPoint b);                     // inclusivo, normalizado
QList<QPoint> rectanglePoints(const QRect& r, bool filled);
QList<QPoint> ellipsePoints(const QRect& r, bool filled);      // elipse inscrita em r
QPoint constrainLineEnd(QPoint from, QPoint to);               // 0°, 45°, 90° e 2:1
QRect constrainSquare(QPoint from, QPoint to);                 // lado max(|dx|,|dy|) + 1, de from na direção de to
// ShapeSession.h
enum class ShapeKind { Line, Rectangle, Ellipse };
struct ShapeOptions { ShapeKind kind = ShapeKind::Line; bool filled = false; StrokeOptions stroke; };
class ShapeSession {
public:
    ShapeSession(Document& doc, int layer, int frame, QRgb color, const ShapeOptions& options);
    ~ShapeSession();                                            // cancela se não houve commit
    bool isActive() const;                                      // mesma regra do StrokeSession (camada válida, visível, destravada)
    void update(QPoint from, QPoint to, bool constrain);       // desfaz a prévia anterior e desenha a nova na cel
    bool commit();                                              // um PaintCommand: "Linha", "Retângulo" ou "Elipse"; false se nada mudou
    void cancel();                                              // devolve a cel ao estado do início
};
```

Regras fixadas:
- `constrainLineEnd`: escolha, entre as direções `(1,0) (2,1) (1,1) (1,2) (0,1)` com os sinais do quadrante de `to − from`, a de menor diferença de ângulo; o comprimento é `k = round(dot(v,u) / dot(u,u))` e o fim é `from + k·u`.
- `ellipsePoints` usa o algoritmo de elipse em retângulo de A. Zingl (aritmética inteira de 64 bits), que funciona com larguras e alturas pares ou ímpares:

```cpp
// a = |x1-x0|, b = |y1-y0|, b1 = b & 1
// dx = 4*(1-a)*b*b, dy = 4*(b1+1)*a*a, err = dx + dy + b1*a*a
// y0 += (b+1)/2; y1 = y0 - b1; a *= 8*a; b1 = 8*b*b;
// do { plot(x1,y0); plot(x0,y0); plot(x0,y1); plot(x1,y1);
//      e2 = 2*err;
//      if (e2 <= dy) { y0++; y1--; err += dy += a; }
//      if (e2 >= dx || 2*err > dy) { x0++; x1--; err += dx += b1; }
// } while (x0 <= x1);
// while (y0 - y1 < b) { plot(x0-1,y0); plot(x1+1,y0++); plot(x0-1,y1); plot(x1+1,y1--); }
```
  Cheia = para cada linha, todos os pixels entre o menor e o maior x do contorno nessa linha. Sem pontos repetidos na saída.
- Formas usam o pincel e a simetria de `options.stroke`: os pontos da forma (contorno ou cheia) são carimbados com `stampPixels`. Na linha, `filled` é ignorado.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void rectFromCornersNormalizes()  { QCOMPARE(rectFromCorners({5, 1}, {2, 4}), QRect(2, 1, 4, 4)); }
void rectangleOutlineAndFilled()  { QCOMPARE(rectanglePoints(QRect(0, 0, 4, 3), false).size(), 10); QCOMPARE(rectanglePoints(QRect(0, 0, 4, 3), true).size(), 12); }
void ellipseOnePixel()            { QCOMPARE(ellipsePoints(QRect(3, 3, 1, 1), false), QList<QPoint>{{3, 3}}); }
void ellipse5x5Outline()          { auto e = ellipsePoints(QRect(0, 0, 5, 5), false);
                                    for (QPoint p : {QPoint(2,0), QPoint(0,2), QPoint(4,2), QPoint(2,4)}) QVERIFY(e.contains(p));
                                    QVERIFY(!e.contains({0, 0})); QVERIFY(!e.contains({2, 2}));
                                    for (QPoint p : e) QVERIFY(e.contains({4 - p.x(), p.y()}) && e.contains({p.x(), 4 - p.y()})); }
void ellipseEvenSizeIsSymmetricAndInside() { auto e = ellipsePoints(QRect(0, 0, 6, 4), false);
                                    for (QPoint p : e) { QVERIFY(QRect(0, 0, 6, 4).contains(p)); QVERIFY(e.contains({5 - p.x(), p.y()})); QVERIFY(e.contains({p.x(), 3 - p.y()})); }
                                    for (int x : {0, 5}) QVERIFY(std::any_of(e.begin(), e.end(), [x](QPoint p) { return p.x() == x; })); }
void ellipseFilledRowsAreContiguous() { /* ellipsePoints(QRect(0,0,7,5), true): contém (3,2); para cada y, os x formam um intervalo sem buracos; contém todos os pontos do contorno */ }
void constrainLineSnaps()         { QCOMPARE(constrainLineEnd({0,0}, {10,1}), QPoint(10, 0)); QCOMPARE(constrainLineEnd({0,0}, {10,4}), QPoint(10, 5));
                                    QCOMPARE(constrainLineEnd({0,0}, {7,7}), QPoint(7, 7)); QCOMPARE(constrainLineEnd({0,0}, {-3,9}), QPoint(-4, 8)); }
void constrainSquareFollowsDirection() { QCOMPARE(constrainSquare({2,2}, {5,9}), QRect(2, 2, 8, 8)); QCOMPARE(constrainSquare({2,2}, {0,1}), QRect(0, 0, 3, 3)); }
// ShapeSession (sprite 16×16)
void lineCommitIsOneStep()        { /* Line: update((1,1),(6,1),false), commit → (1..6, 1) pintados; 1 passo "Linha" */ }
void updateReplacesPreview()      { /* update((1,1),(6,1)) e depois update((1,1),(1,6)) → (6,1) voltou a ser transparente, (1,6) pintado */ }
void cancelRestoresCel()          { /* (3,3) azul; Rectangle cheio update((0,0),(5,5)); cancel → só (3,3) azul; 0 passos */ }
void destructorCancels()          { /* sessão destruída sem commit → cel como antes; 0 passos */ }
void shiftMakesCircle()           { /* Ellipse, update((0,0),(6,3),true) → pinta dentro de QRect(0,0,7,7): (3,6) pintado */ }
void shapeWithCornerOutsideClips(){ /* Rectangle update((-5,-5),(3,3)) → (3,0) e (0,3) pintados; sem travar */ }
void shapeOnLockedLayerDoesNothing() { /* camada travada: isActive()==false, update não muda nada, commit()==false */ }
void shapeUsesSymmetry()          { /* Line com simetria horizontal, (1,1)→(3,1) → (12..14, 1) também pintados */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R shapes` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `ShapeAlgorithms` e `ShapeSession` (a prévia restaura de uma cópia da cel do início só o retângulo desenhado na prévia anterior).
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev -R shapes` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "Core: line, rectangle and ellipse tools with constraints and live preview"`

---

### Task 4: Balde, conta-gotas e composição parcial

**Files:**
- Create: `src/core/FloodFill.h/.cpp`
- Modify: `src/core/Composite.h/.cpp`
- Test: `tests/tst_fill.cpp`, `tests/tst_composite.cpp` (novos casos)

**Interfaces:**
- Produces:
```cpp
// FloodFill.h
bool colorsMatch(QRgb a, QRgb b, int tolerancePercent);   // alfa 0 = todos iguais (0,0,0,0); limiar = round(tol*255/100) na maior diferença de canal RGBA
QRect floodFill(QImage& image, QPoint seed, QRgb color, int tolerancePercent, bool contiguous); // devolve o retângulo alterado; vizinhança 4; sem recursão
bool fillAt(Document& doc, int layer, int frame, QPoint seed, QRgb color, int tolerancePercent, bool contiguous); // um passo "Preencher"; false se camada inativa, semente fora ou nada mudou
// Composite.h
void compositeRegion(QImage& target, const Sprite& sprite, int frame, const QRect& region); // target ARGB32 do tamanho do sprite; refaz só region
std::optional<QRgb> colorAt(const Sprite& sprite, int frame, QPoint p);                    // cor visível composta; nullopt fora do sprite
```
`floodFill` contíguo usa preenchimento por linhas (scanline) com pilha explícita. A cor de referência é a da semente na cel (cel nula = transparente). Global = todos os pixels da cel que combinam com a referência.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_fill.cpp
void toleranceZeroIsExact()           { QVERIFY(colorsMatch(qRgba(10,20,30,255), qRgba(10,20,30,255), 0)); QVERIFY(!colorsMatch(qRgba(10,20,30,255), qRgba(11,20,30,255), 0)); }
void transparentPixelsAllMatch()      { QVERIFY(colorsMatch(qRgba(255,0,0,0), qRgba(0,9,0,0), 0)); }
void toleranceUsesMaxChannel()        { QVERIFY(colorsMatch(qRgba(0,0,0,255), qRgba(25,0,0,255), 10)); QVERIFY(!colorsMatch(qRgba(0,0,0,255), qRgba(27,0,0,255), 10)); }
void contiguousStopsAtWall()          { /* 8×8 transparente com coluna x=4 preta; semente (1,1) → x 0..3 preenchidos, x 5..7 transparentes; retângulo (0,0,4,8) */ }
void diagonalGapDoesNotLeak()         { /* parede em diagonal de (0,0) a (7,7): semente (6,1) não pinta (1,6) (vizinhança 4) */ }
void globalFillsAllMatching()         { /* dois quadrados vermelhos separados; global a partir de um → os dois mudam */ }
void fillAtIsOneUndoStep()            { /* fillAt em sprite 16×16 vazio → todos os pixels com a cor; 1 passo "Preencher"; undo → transparente */ }
void fillAtSameColorPushesNothing()   { /* cel cheia de vermelho, fillAt vermelho tolerância 0 → false, 0 passos */ }
void fillAtOnLockedOrHiddenLayer()    { /* false e 0 passos */ }
void hugeFillIsFastAndIterative()     { /* sprite 2048×2048 vazio, QElapsedTimer: fillAt contíguo termina em < 1000 ms e pinta (2047,2047) */ }
// tst_composite.cpp
void regionMatchesFullComposite()     { /* 2 camadas com pixels; target = compositeFrame; muda um pixel da camada 1; compositeRegion(target, s, 0, QRect(p,1×1)) → target == compositeFrame(s,0) */ }
void regionLeavesOutsideUntouched()   { /* target preenchido de verde; compositeRegion com QRect(0,0,2,2) → (5,5) continua verde */ }
void colorAtReturnsVisibleColor()     { /* camada 1 oculta com vermelho sobre camada 0 azul → colorAt == azul; fora do sprite → nullopt */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "fill|composite"` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `FloodFill` e as funções novas de `Composite` (`compositeFrame` passa a usar `compositeRegion` com o retângulo inteiro).
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev -R "fill|composite"` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "Core: bucket fill (contiguous/global, tolerance), colour picking and partial compositing"`

---

### Task 5: Seleção, área de transferência, conteúdo solto e transformações

**Files:**
- Modify: `src/core/Document.h/.cpp`
- Create: `src/core/SelectionCommand.h/.cpp`, `src/core/RegionOps.h/.cpp`, `src/core/FloatingSelection.h/.cpp`
- Test: `tests/tst_selection.cpp`

**Interfaces:**
- Produces:
```cpp
// Document (novos membros)
QRect selection() const;                 // vazio = sem seleção; sempre dentro do sprite
void setSelection(const QRect& r);       // recorta ao sprite; emite selectionChanged se mudou; NÃO entra no desfazer
signals: void selectionChanged(const QRect& rect);
// SelectionCommand.h — usado como filho de comandos compostos
class SelectionCommand : public QUndoCommand { public: SelectionCommand(Document* doc, QRect before, QRect after, QUndoCommand* parent = nullptr); };
// RegionOps.h — agem na seleção, ou na cel inteira se não houver seleção. Camada inativa ou nada a mudar → false, sem passo.
QImage copySelection(const Document& doc, int layer, int frame);              // cel nula → imagem transparente do tamanho da região
bool deleteSelection(Document& doc, int layer, int frame);                    // "Apagar"
bool cutSelection(Document& doc, int layer, int frame, QImage* copied);       // "Recortar"
bool flipSelection(Document& doc, int layer, int frame, Qt::Orientation o);   // "Espelhar horizontal" (Qt::Horizontal = esquerda↔direita) / "Espelhar vertical"
bool rotateSelection(Document& doc, int layer, int frame, bool clockwise);   // "Girar 90° horário" / "Girar 90° anti-horário"
// FloatingSelection.h
class FloatingSelection {
public:
    static std::unique_ptr<FloatingSelection> lift(Document& doc, int layer, int frame);   // levanta a seleção (ou a cel inteira); nullptr se camada inativa ou cel nula
    static std::unique_ptr<FloatingSelection> paste(Document& doc, int layer, int frame, const QImage& image, QPoint topLeft); // nullptr se camada inativa ou imagem nula
    ~FloatingSelection();                 // confirma se não houve commit nem cancel
    QPoint position() const;  QRect rect() const;   // rect = posição + tamanho do conteúdo (pode passar do sprite)
    void moveTo(QPoint topLeft);          // atualiza a cel e a seleção ao vivo; nada entra no desfazer
    bool commit();                        // um passo composto ("Mover" ou "Colar"): PaintCommand + SelectionCommand; false se nada mudou
    void cancel();                        // devolve cel e seleção ao estado de antes
};
```

Regras fixadas:
- Comandos compostos usam `QUndoCommand` pai com filhos (`PaintCommand` com o retângulo da união origem∪destino recortado ao sprite, e `SelectionCommand`).
- `rotateSelection`: região `r` → retângulo novo `QRect(r.x() + (r.width() - r.height()) / 2, r.y() + (r.height() - r.width()) / 2, r.height(), r.width())` (divisão inteira do C++). A origem é limpa, o conteúdo girado vai para o retângulo novo recortado ao sprite. Se havia seleção, ela vira o retângulo novo ∩ sprite.
- Conteúdo solto: ao levantar, a região de origem é limpa na base. A cel mostra a base com o conteúdo desenhado por cima em `SourceOver` (pixels transparentes do conteúdo não apagam o que está embaixo). Ao colar, a base é a cel intacta. Sem seleção ao levantar, a seleção continua vazia durante e depois; com seleção (ou ao colar), a seleção acompanha `rect() ∩ sprite`.
- O conteúdo guarda os pixels que saem do sprite enquanto é movido; só o `commit` descarta o que ficou fora.

- [ ] **Step 1: Escrever os testes que falham** (sprite 16×16; `R` = vermelho, `B` = azul)

```cpp
void setSelectionClipsAndSignals()     { /* setSelection(QRect(-2,-2,6,6)) → selection()==QRect(0,0,4,4); 1 sinal; mesmo valor de novo → 0 sinais; undoStack().count()==0 */ }
void copyReturnsRegion()               { /* R em (2,2), seleção QRect(2,2,2,2) → imagem 2×2 com (0,0)==R */ }
void deleteClearsSelectionOneStep()    { /* R em (2,2) e (9,9), seleção QRect(0,0,4,4), deleteSelection → (2,2) transparente, (9,9) R; 1 passo "Apagar"; undo restaura */ }
void deleteWithoutSelectionClearsLayer(){ /* sem seleção → cel toda transparente */ }
void cutCopiesAndClears()              { /* cutSelection devolve a imagem e limpa; 1 passo "Recortar" */ }
void flipHorizontalInsideSelection()   { /* seleção QRect(0,0,4,1), R em (0,0) → flip horizontal → R em (3,0), (0,0) transparente */ }
void rotateNonSquareSelection()        { /* seleção QRect(2,2,4,2), R em (2,2), girar horário → selection()==QRect(3,1,2,4); R em (4,1); 1 passo; undo → seleção e pixels como antes */ }
void rotateAtBorderClips()             { /* seleção QRect(0,0,6,2) girar → sem travar, selection() dentro do sprite */ }
void opsOnLockedLayerDoNothing()       { /* camada travada: delete/cut/flip/rotate → false; lift e paste → nullptr; 0 passos */ }
void liftMoveCommitMovesPixels()       { /* R em (2,2), seleção QRect(2,2,1,1), lift, moveTo(5,5) → durante: (5,5)==R e (2,2) transparente e selection()==QRect(5,5,1,1); undoStack().count()==0; commit → 1 passo "Mover"; undo → R em (2,2), seleção QRect(2,2,1,1) */ }
void liftWithoutMoveCommitsNothing()   { /* lift, commit sem mover → false, 0 passos, cel igual */ }
void movingOverPixelsKeepsThemUntilCommit() { /* B em (5,5), R em (2,2) selecionado; lift, moveTo(5,5), moveTo(8,8) → (5,5)==B de novo */ }
void contentSurvivesLeavingSprite()    { /* lift, moveTo(14,2) (meio fora), moveTo(2,2) de volta → conteúdo completo */ }
void cancelRestoresEverything()        { /* lift, moveTo, cancel → cel e seleção como antes; 0 passos */ }
void liftWithoutSelectionMovesLayer()  { /* sem seleção, R em (0,0), lift, moveTo(3,0), commit → R em (3,0); selection() continua vazia */ }
void pasteBiggerThanSpriteClips()      { /* paste de imagem 20×20 R em (0,0) → cel toda R; commit → 1 passo "Colar"; selection()==QRect(0,0,16,16) */ }
void pasteKeepsTransparentHoles()      { /* B em (1,1); paste 3×3 transparente com R no centro em (0,0) → (1,1)==R, e (0,0) mantém o que havia */ }
void destructorCommits()               { /* lift, moveTo(4,4), destruir → 1 passo */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R selection` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** os membros de `Document`, `SelectionCommand`, `RegionOps` e `FloatingSelection`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: selection, clipboard ops, floating content and flip/rotate"`

---

### Task 6: Operações de camada e de paleta

**Files:**
- Modify: `src/core/Sprite.h/.cpp`, `src/core/Document.h/.cpp`
- Create: `src/core/LayerOps.h/.cpp`, `src/core/PaletteOps.h/.cpp`
- Test: `tests/tst_layerops.cpp`, `tests/tst_paletteops.cpp`

**Interfaces:**
- Produces:
```cpp
// Sprite
struct LayerData { LayerInfo info; std::vector<QImage> cels; };   // uma cel por quadro
std::vector<LayerData> layersSnapshot() const;
void restoreLayers(std::vector<LayerData> layers);                 // cada LayerData com frameCount() cels; ao menos uma camada
// Document (novos sinais e notificações)
signals: void layersChanged(); void paletteChanged();
void notifyLayersChanged();  void notifyPaletteChanged();
// LayerOps.h — cada função empilha um passo e devolve false/-1 se não fizer nada
int  addLayer(Document& doc, int above);                       // "Nova camada", acima de `above`; nome "Camada N"; devolve o índice novo
int  duplicateLayer(Document& doc, int layer);                 // "Duplicar camada", acima da original; nome "<nome> cópia"
bool deleteLayer(Document& doc, int layer);                    // "Apagar camada"; recusa se for a única
bool renameLayer(Document& doc, int layer, const QString& name); // "Renomear camada"; nome aparado; recusa vazio ou igual
bool moveLayer(Document& doc, int from, int to);               // "Mover camada"
bool setLayerVisible(Document& doc, int layer, bool visible);  // "Mostrar camada" / "Ocultar camada"
bool setLayerLocked(Document& doc, int layer, bool locked);    // "Travar camada" / "Destravar camada"
bool setLayerOpacity(Document& doc, int layer, int percent);   // "Opacidade da camada"; limita 0–100; passos seguidos na mesma camada se fundem
bool mergeLayerDown(Document& doc, int layer);                 // "Mesclar com a de baixo"; recusa camada 0 ou se uma das duas estiver travada
// PaletteOps.h
constexpr int kMaxPaletteColors = 256;
bool setPaletteColors(Document& doc, const QList<QRgb>& colors, const QString& text); // recusa se igual ou se passar de 256
```

Regras fixadas:
- Todas as operações de camada usam um único comando de instantâneo (`layersSnapshot` antes e depois); undo/redo chamam `restoreLayers` e `notifyLayersChanged()`. A opacidade usa `QUndoCommand::id()` + `mergeWith` para fundir passos seguidos da mesma camada.
- "Camada N": N = 1 + o maior n entre os nomes no formato `Camada <n>`; sem nenhum, N = número de camadas + 1.
- Mesclar: para cada quadro, a cel de baixo recebe a de cima desenhada em `SourceOver` com a opacidade da de cima (a visibilidade da de cima é ignorada, para não perder pixels); a de cima é removida; a de baixo mantém nome, opacidade, visibilidade e bloqueio.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_layerops.cpp (sprite 8×8 com "Camada 1")
void addNamesAndPlacesAbove()       { /* addLayer(doc, 0) == 1; nome "Camada 2"; renomear para "Fundo", addLayer(doc,1) → "Camada 2"; 3 passos; layersChanged emitido a cada um */ }
void duplicateCopiesPixelsAndName() { /* R em (1,1) na camada 0; duplicateLayer(doc,0) == 1; nome "Camada 1 cópia"; cel(1,0).pixel(1,1)==R; pintar na cópia não muda a original */ }
void deleteRefusesLastLayer()       { /* deleteLayer(doc,0) == false com 1 camada; 0 passos */ }
void deleteAndUndoRestoresCels()    { /* 2 camadas com pixels; deleteLayer(doc,0) → 1 camada; undo → 2 camadas e os mesmos pixels nas duas */ }
void renameTrimsAndRefusesEmpty()   { /* renameLayer(doc,0,"  Corpo ") → "Corpo"; renameLayer(doc,0,"   ") == false */ }
void moveReorders()                 { /* A,B,C (0..2): moveLayer(doc,0,2) → B,C,A; moveLayer(doc,0,5) == false */ }
void visibilityAndLockAreUndoable() { /* setLayerVisible(false) → 1 passo; undo → visível; setLayerLocked(true) → locked */ }
void opacityStepsMerge()            { /* setLayerOpacity 80, 60, 40 → 1 passo, opacidade 40; undo → 100; setLayerOpacity(doc,0,150) → 100 limitado (nada muda → false) */ }
void mergeDownBlendsWithOpacity()   { /* camada 0 azul em (1,1); camada 1 R em (1,1) e (2,2) com opacidade 100 → mesclar → 1 camada, (1,1)==R, (2,2)==R; undo → 2 camadas iguais às de antes */ }
void mergeDownRefusals()            { /* camada 0 → false; camada de cima travada → false */ }
void undoOfStructureEmitsLayersChanged() { /* QSignalSpy(layersChanged) conta 1 em undo e 1 em redo */ }
// tst_paletteops.cpp
void setColorsIsOneStep()           { /* setPaletteColors(doc, {R,B}, "Editar cor") → colors()=={R,B}; 1 passo; paletteChanged 1×; undo → paleta padrão de 32 */ }
void sameColorsPushesNothing()      { /* mesma lista → false */ }
void moreThan256IsRefused()         { /* lista de 257 → false */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "layerops|paletteops"` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** a API de instantâneos do `Sprite`, os sinais do `Document`, `LayerOps` e `PaletteOps`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Core: undoable layer and palette operations"`

---

### Task 7: Canvas com todas as ferramentas

**Files:**
- Create: `src/ui/ToolOptions.h`
- Modify: `src/ui/CanvasView.h/.cpp`
- Test: `tests/tst_canvasview.cpp` (novos casos; os antigos continuam passando)

**Interfaces:**
- Consumes: Tasks 1–6.
- Produces:
```cpp
// ToolOptions.h
struct ToolOptions { BrushOptions brush; SymmetryOptions symmetry; bool shapeFilled = false; bool fillContiguous = true; int fillTolerance = 0; };
// CanvasView.h
enum class Tool { Pencil, Eraser, Bucket, Line, Rectangle, Ellipse, Select, Move, Eyedropper };
void setTool(Tool t);                            // encerra a interação em andamento; fora de Select/Move, confirma o conteúdo solto
void setToolOptions(const ToolOptions& o);  const ToolOptions& toolOptions() const;
int currentLayer() const;  int currentFrame() const;   // setCurrentLayer/Frame confirmam o conteúdo solto
void setCustomGrid(int cell);  int customGrid() const;  // 0 = desligada; tamanho da célula em pixels do sprite
bool hasFloating() const;
void commitFloating();  void cancelFloating();
void finishInteraction();                        // confirma traço, forma ou conteúdo solto em andamento
void pasteImage(const QImage& image);           // conteúdo solto no canto da seleção, ou em (0,0) sem seleção; troca para a ferramenta Move
signals: void colorPicked(QRgb color, bool primary);
```

Comportamento fixado:
- **Lápis/Borracha:** `StrokeSession` com `StrokeOptions{options.brush, options.symmetry}` (pixel-perfect só no Lápis). **Balde:** `fillAt` no clique, com a cor do botão. **Linha/Retângulo/Elipse:** `ShapeSession` (pressiona → `update` a cada movimento, Shift = `constrain` → solta = `commit`; Esc durante o arrasto = `cancel`). **Conta-gotas:** `colorAt` no clique e no arrasto → `colorPicked(cor, botão == esquerdo)`.
- **Alt** segurado ao pressionar com Lápis, Borracha, Balde, Linha, Retângulo ou Elipse = conta-gotas nesse clique (nenhum passo no histórico).
- **Seleção:** pressionar dentro da seleção atual levanta e arrasta (como Mover); fora, arrastar desenha o retângulo (`rectFromCorners`) e soltar define a seleção; clicar sem mudar de pixel desmarca. Começar uma seleção nova confirma o conteúdo solto.
- **Mover:** arrastar move o conteúdo solto; se não houver, levanta a seleção (ou a camada inteira) primeiro. Soltar o botão **não** confirma. Enter confirma, Esc cancela.
- **Caneta com a ponta-borracha** (`QPointingDevice::PointerType::Eraser`) apaga, qualquer que seja a ferramenta de desenho.
- **Sobreposições:** contorno da pegada do pincel (união das células, preto por fora e branco por dentro) no Lápis e na Borracha; nas demais, o contorno de 1 pixel da fase 1. Seleção: retângulo tracejado preto sobre linha branca, 1 px. Eixos de simetria: linha tracejada `#5cc8ff`. Grade personalizada: linhas `rgba(92,200,255,110)` a cada `cell` pixels quando `cell × zoom ≥ 4`.
- **Desempenho:** em `pixelsChanged`, recompõe só o retângulo recebido com `compositeRegion`; `layersChanged` e troca de quadro recompõem tudo.

- [ ] **Step 1: Escrever os testes que falham** (widget 400×400, documento 16×16, zoom 16; mesmos helpers da fase 1)

```cpp
void brushOptionsApply()            { /* options size 3; clique em (5,5) → 9 pixels primários */ }
void pixelPerfectStroke()           { /* size 1 + pixelPerfect; arrastar (1,1)→(2,1)→(2,2) → (2,1) transparente */ }
void bucketFillsRegion()            { /* Bucket; clique em (3,3) → (0,0) e (15,15) primários; 1 passo */ }
void lineWithShiftSnaps()           { /* Line; arrastar (1,1)→(10,2) com Shift → (1..10, 1) primários e (10,2) transparente; 1 passo */ }
void escCancelsShapeDrag()          { /* Rectangle; pressionar (1,1), mover (5,5), Esc, soltar → cel vazia; 0 passos */ }
void ellipseOutline()               { /* Ellipse; arrastar (0,0)→(4,4) → (2,0) e (0,2) pintados, (0,0) não */ }
void eyedropperButtons()            { /* (3,3) azul; Eyedropper: clique esquerdo → colorPicked(azul, true); direito → colorPicked(azul, false) */ }
void altPicksWithoutPainting()      { /* Pencil; Alt+clique em (3,3) azul → colorPicked(azul,true); 0 passos novos */ }
void selectDragAndClickDeselect()   { /* Select; arrastar (2,2)→(5,4) → selection()==QRect(2,2,4,3); clique simples → selection() vazia */ }
void moveSelectionThenEnterCommits(){ /* R em (2,2) por traço; seleção QRect(2,2,1,1); Move: arrastar (2,2)→(5,5) → hasFloating(); Enter → (5,5)==primária, (2,2) vazia; total 2 passos */ }
void escCancelsFloating()           { /* mesmo arrasto; Esc → hasFloating()==false; (2,2) como antes; 1 passo (só o traço) */ }
void switchingToPencilCommitsFloating() { /* com conteúdo solto, setTool(Pencil) → hasFloating()==false e 1 passo "Mover" a mais */ }
void switchingLayerCommitsFloating() { /* com conteúdo solto, setCurrentLayer(1) (documento com 2 camadas) → hasFloating()==false e o "Mover" foi para a camada 0 */ }
void moveWithoutSelectionMovesLayer() { /* sem seleção; Move: arrastar (0,0)→(2,0); Enter → conteúdo deslocado 2 pixels */ }
void pasteImageFloatsAtSelection()  { /* seleção QRect(4,4,2,2); pasteImage(2×2 R) → hasFloating(), tool()==Move, (4,4)==R; Enter → 1 passo "Colar" */ }
void tabletEraserTipErases()        { /* cel cheia; Pencil; QTabletEvent com PointerType::Eraser em (6,6) → (6,6) transparente */ }
void hiddenLayerRepaints()          { /* pinta (0,0); setLayerVisible(doc,0,false) → grab no centro da célula (0,0) não é a primária */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R canvasview` → Expected: falha de compilação (`ToolOptions.h`, `Tool::Bucket` etc. não existem).
- [ ] **Step 3: Implementar** as ferramentas, as sobreposições e a recomposição parcial no `CanvasView`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "UI: canvas tools (bucket, shapes, selection, move, eyedropper), overlays and partial repaint"`

---

### Task 8: Painéis Paleta e Pincel

**Files:**
- Create: `src/ui/PalettePanel.h/.cpp`, `src/ui/ToolOptionsPanel.h/.cpp`
- Test: `tests/tst_palettepanel.cpp`, `tests/tst_tooloptionspanel.cpp` (ambos `UI`)

**Interfaces:**
- Consumes: Task 6 (`setPaletteColors`, `paletteChanged`), Task 7 (`ToolOptions`).
- Produces:
```cpp
class PalettePanel : public QWidget { Q_OBJECT
public:
    explicit PalettePanel(QWidget* parent = nullptr);
    void setDocument(Document* doc);              // nullptr permitido; acompanha paletteChanged
    void setCurrentColor(QRgb c);                 // cor que "Adicionar" acrescenta (a primária)
    int selectedIndex() const;                    // -1 = nenhuma
    QRect cellRect(int index) const;              // em coordenadas do filho "paletteGrid"
    std::function<std::optional<QRgb>(QRgb current)> askColor;   // padrão: QColorDialog com ShowAlphaChannel ("Editar cor")
signals:
    void colorClicked(QRgb color, bool primary);  // esquerdo → true, direito → false
};
class ToolOptionsPanel : public QWidget { Q_OBJECT
public:
    explicit ToolOptionsPanel(QWidget* parent = nullptr);
    ToolOptions options() const;
    void setOptions(const ToolOptions& o);        // atualiza os controles sem emitir
    void setSpriteSize(QSize s);                  // limites dos eixos (0..largura, 0..altura) e eixos de volta ao centro
signals:
    void optionsChanged(const ToolOptions& o);
};
```

Paleta: filho `paletteGrid` desenhado à mão, células de 16×16 px, colunas = `max(1, largura / 16)`, a selecionada com contorno branco + preto. Clique seleciona e emite `colorClicked`. Arrastar uma célula até outra posição move a cor ("Mover cor"). Duplo clique chama `askColor` ("Editar cor"). Botões `addColorButton` ("Adicionar", "Adicionar cor") e `removeColorButton` ("Remover", "Remover cor", desabilitado sem seleção). Cada ação é um passo via `setPaletteColors`.

Pincel: `sizeSpin` (1–32, "Tamanho"), `tipCombo` ("Quadrada", "Redonda"), `pixelPerfectCheck` ("Pixel-perfect"), `filledCheck` ("Formas preenchidas"), `contiguousCheck` ("Contíguo", marcado), `toleranceSpin` (0–100, "Tolerância"), `symmetryHCheck` ("Espelhar ↔"), `symmetryVCheck` ("Espelhar ↕"), `axisXSpin` e `axisYSpin` (`QDoubleSpinBox`, passo 0,5; o valor `v` vira `axis2 = round(2v)`).

- [ ] **Step 1: Escrever os testes que falham**

```cpp
// tst_palettepanel.cpp (documento 16×16 com a paleta padrão; painel 200×300)
void showsDocumentPalette()       { /* cellRect(31) válido e dentro do paletteGrid; cellRect(32) vazio */ }
void clickEmitsColorPerButton()   { /* esquerdo em cellRect(13) → colorClicked(#f2a43c, true); direito → (…, false); selectedIndex()==13 */ }
void addAppendsCurrentColor()     { /* setCurrentColor(R); clicar addColorButton → 33 cores, última R; 1 passo */ }
void removeDeletesSelected()      { /* selecionar 0, clicar removeColorButton → 31 cores, primeira = antiga 1 */ }
void dragReorders()               { /* pressionar em cellRect(0), mover e soltar em cellRect(3) → colors()[3] == antiga 0; 1 passo "Mover cor" */ }
void doubleClickEditsViaHook()    { /* askColor devolve B; duplo clique em cellRect(2) → colors()[2]==B */ }
void followsUndo()                { /* depois de adicionar, undo → cellRect(32) vazio de novo */ }
// tst_tooloptionspanel.cpp
void defaults()                   { /* size 1, Square, sem pixelPerfect, sem filled, contíguo, tolerância 0, sem simetria */ }
void controlsEmitOptions()        { /* sizeSpin=5 → optionsChanged com brush.size==5; tipCombo "Redonda" → Round; toleranceSpin=30 → 30 */ }
void axisMapsToHalfPixels()       { /* setSpriteSize(16,16) → axisXSpin==8.0; axisXSpin=7.5 → options().symmetry.axisX2==15 */ }
void setOptionsDoesNotEmit()      { /* QSignalSpy; setOptions(...) → 0 sinais e controles atualizados */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R "palettepanel|tooloptionspanel"` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `PalettePanel` e `ToolOptionsPanel`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev -R "palettepanel|tooloptionspanel"` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "UI: palette and brush panels"`

---

### Task 9: Painel Camadas

**Files:**
- Create: `src/ui/LayersPanel.h/.cpp`
- Test: `tests/tst_layerspanel.cpp` (`UI`)

**Interfaces:**
- Consumes: Task 6 (`LayerOps`, `layersChanged`).
- Produces:
```cpp
class LayersPanel : public QWidget { Q_OBJECT
public:
    explicit LayersPanel(QWidget* parent = nullptr);
    void setDocument(Document* doc);         // nullptr permitido; camada atual volta a 0
    int currentLayer() const;  void setCurrentLayer(int layer);
signals:
    void currentLayerChanged(int layer);
};
```

Layout: `layerList` (`QListWidget`, arrastar para reordenar com `InternalMove`), a camada de cima na primeira linha. Cada item: texto = nome (editável com duplo clique → `renameLayer`), caixa de seleção = visível (`setLayerVisible`), ícone de cadeado 12×12 desenhado no código quando travada. Embaixo: `lockButton` ("Travar", marcável, da camada atual), `opacitySlider` (0–100, "Opacidade", `setLayerOpacity` a cada valor), e os botões `addLayerButton` ("Nova"), `duplicateLayerButton` ("Duplicar"), `deleteLayerButton` ("Apagar", desabilitado com uma camada), `moveLayerUpButton` ("Subir"), `moveLayerDownButton` ("Descer") e `mergeDownButton` ("Mesclar abaixo", desabilitado na camada 0). Em `layersChanged`, a lista é refeita e a camada atual é limitada a `0..layerCount-1`. Nova e Duplicar tornam atual a camada criada; Subir/Descer/arrastar acompanham a camada movida.

- [ ] **Step 1: Escrever os testes que falham** (documento 8×8 com camadas A, B, C — índices 0..2)

```cpp
void listsTopFirst()               { /* textos das linhas: "C", "B", "A" */ }
void clickingRowSelectsLayer()     { /* setCurrentItem na linha 2 → currentLayerChanged(0) */ }
void addAndDuplicateSelectNewLayer(){ /* atual 0; addLayerButton → 4 camadas, currentLayer()==1; duplicateLayerButton → currentLayer()==2 */ }
void deleteDisabledWithOneLayer()  { /* documento de 1 camada → deleteLayerButton desabilitado */ }
void checkboxTogglesVisibility()   { /* desmarcar a linha de "B" → layer(1).visible==false; 1 passo */ }
void lockButtonLocksCurrent()      { /* atual 2; lockButton → layer(2).locked; ícone presente na linha */ }
void opacitySliderIsOneStep()      { /* opacitySlider 80, 50 → opacidade 50; 1 passo */ }
void editingNameRenames()          { /* item->setText("Corpo") → layer(2).name=="Corpo" */ }
void moveButtonsFollowLayer()      { /* atual 0; moveLayerUpButton → ordem B,A,C e currentLayer()==1 */ }
void dragReorders()                { /* layerList->model()->moveRow(QModelIndex(), 0, QModelIndex(), 3) → ordem C,A,B (C foi para baixo) */ }
void mergeDownButton()             { /* atual 2; mergeDownButton → 2 camadas */ }
void followsUndoAndClamps()        { /* atual 3 após addLayer; undo → 3 camadas e currentLayer()==2 */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R layerspanel` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `LayersPanel`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev -R layerspanel` → Expected: PASS.
- [ ] **Step 5: Commit** — `git commit -m "UI: layers panel"`

---

### Task 10: Janela principal com docks, menus e atalhos

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`
- Test: `tests/tst_mainwindow.cpp` (casos novos; `menusHaveExactTexts` e `shortcutsMatchSpecOnEveryPlatform` atualizados)

**Interfaces:**
- Consumes: Tasks 5–9.
- Produces: `PalettePanel* palettePanel() const; LayersPanel* layersPanel() const; ToolOptionsPanel* toolOptionsPanel() const;` na `MainWindow`.

Montagem fixada:
- Barra de ferramentas vertical `toolsToolBar` ("Ferramentas") na área esquerda, com as 9 ferramentas exclusivas (Lápis B, Borracha E, Balde G, Linha L, Retângulo U, Elipse Shift+U, Seleção M, Mover V, Conta-gotas I) e o `ColorSwatches` embaixo. Ícones ficam para a fase 5; os botões mostram o texto.
- Docks à direita: `paletteDock` ("Paleta"), `layersDock` ("Camadas"), `toolOptionsDock` ("Pincel"), cada um movível, solto e fechável. O menu **Ver** ganha "Painéis" com as `toggleViewAction()` dos três.
- Menus (texto exato): **Arquivo** (igual à fase 1), **Editar** (Desfazer, Refazer, —, Recortar, Copiar, Colar, Apagar, —, Selecionar tudo, Desmarcar), **Imagem** (Espelhar horizontal, Espelhar vertical, Girar 90° horário, Girar 90° anti-horário), **Ver** (Ajustar à janela, 100%, Grade de pixel, Grade personalizada ▸ [Desligada, 8×8, 16×16, 32×32, 64×64, exclusivas], Painéis ▸).
- **Desfazer/Refazer** passam a ser ações próprias (texto "Desfazer"/"Refazer" + " " + texto do comando quando houver; habilitadas por `canUndo`/`canRedo`, e Desfazer também quando há conteúdo solto). Desfazer com conteúdo solto = `cancelFloating()`; senão `finishInteraction()` e `undo()`. Refazer = `finishInteraction()` e `redo()`.
- Antes de salvar, Novo, Abrir, fechar, Recortar, Copiar, Apagar e transformações: `canvas()->finishInteraction()`. Colar: imagem da `QGuiApplication::clipboard()` → `pasteImage`. Copiar/Recortar: `QClipboard::setImage`. Sem seleção, Copiar/Recortar/Apagar/Espelhar/Girar agem na camada inteira.
- Ligações: `PalettePanel::colorClicked` → primária/secundária do `ColorSwatches`; primária → `PalettePanel::setCurrentColor`; `CanvasView::colorPicked` → `ColorSwatches`; `LayersPanel::currentLayerChanged` → `CanvasView::setCurrentLayer`; `ToolOptionsPanel::optionsChanged` → `CanvasView::setToolOptions`; novo documento → `setDocument` nos painéis e `setSpriteSize` no Pincel.
- Layout: em `closeEvent` aceito, `QSettings().setValue("janela/geometria", saveGeometry())` e `("janela/estado", saveState())`; no construtor, `restoreGeometry`/`restoreState` se existirem. Os testes usam `QCoreApplication::setOrganizationName("ArtLab-teste")` e limpam essas chaves no `init()`.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void menusHaveExactTexts()          { /* barra: {"Arquivo","Editar","Imagem","Ver"}; ações: "Recortar","Copiar","Colar","Apagar","Selecionar tudo","Desmarcar","Espelhar horizontal","Espelhar vertical","Girar 90° horário","Girar 90° anti-horário","16×16" + as da fase 1 */ }
void shortcutsMatchSpecOnEveryPlatform() { /* casos da fase 1 + Balde G, Linha L, Retângulo U, Elipse Shift+U, Seleção M, Mover V, Conta-gotas I, Recortar Ctrl+X, Copiar Ctrl+C, Colar Ctrl+V, Apagar Delete, Selecionar tudo Ctrl+A, Desmarcar Ctrl+D, Espelhar horizontal Shift+H, Espelhar vertical Shift+V */ }
void docksAndToolbarExist()         { /* findChild<QDockWidget*>("paletteDock"/"layersDock"/"toolOptionsDock") com títulos "Paleta","Camadas","Pincel"; toolBarArea(toolsToolBar)==Qt::LeftToolBarArea */ }
void layoutPersistsBetweenSessions(){ /* janela 1: show, layersDock->hide(), close() → janela 2: show → layersDock oculto */ }
void copyPasteRoundTrip()           { /* traço em (1,1); Selecionar tudo; Copiar → clipboard()->image().size()==32×32; Desmarcar; Colar → canvas()->hasFloating(); Enter → 1 passo "Colar" */ }
void undoWhileFloatingCancelsIt()   { /* conteúdo solto movido; Desfazer → hasFloating()==false; a cel volta ao estado antes do levantamento; o traço anterior continua (1 passo) */ }
void saveCommitsFloating()          { /* conteúdo solto; saveTo(tmp) → hasFloating()==false; reabrir mostra os pixels na posição nova */ }
void eyedropperAndPaletteSetSwatches() { /* emitir canvas colorPicked(B,false) → secondary()==B; palettePanel colorClicked(R,true) → primary()==R */ }
void layerPanelDrivesCanvas()       { /* addLayer pelo painel → canvas()->currentLayer()==1 */ }
void flipActionMirrorsLayer()       { /* (0,0) pintado; "Espelhar horizontal" → (31,0) pintado; 1 passo */ }
void customGridMenu()               { /* acionar "16×16" → canvas()->customGrid()==16; "Desligada" → 0 */ }
void brushPanelDrivesCanvas()       { /* sizeSpin=4 no painel → canvas()->toolOptions().brush.size==4 */ }
void screenshot()                   { /* como na fase 1 (ARTLAB_SCREENSHOT), agora com os docks, duas camadas e uma seleção ativa */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `ctest --preset dev -R mainwindow` → Expected: falha de compilação (`palettePanel()` etc. não existem).
- [ ] **Step 3: Implementar** a montagem na `MainWindow`.
- [ ] **Step 4: Rodar todos os testes** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Ver o programa rodando** — `timeout 3 env QT_QPA_PLATFORM=offscreen ./build/dev/src/app/artlab; echo $?` → `124`. Depois `ARTLAB_SCREENSHOT=<scratch>/fase2.png ctest --preset dev -R mainwindow`, abrir a imagem e conferir: barra de ferramentas vertical com as 9 ferramentas, docks Paleta/Camadas/Pincel à direita, menus Arquivo/Editar/Imagem/Ver, seleção tracejada e pixels nítidos.
- [ ] **Step 6: Commit, push e CI** — `git commit -m "UI: main window with tool bar, docks, edit/image menus and saved layout"`, `git push` e esperar `success` nas duas plataformas.

---

## Fora desta fase (vai para as próximas)

Importar e exportar paletas `.gpl`/`.hex` (fase 4, junto com os outros formatos). Ícones próprios das ferramentas, seleção animada ("formigas marchando") e opções do Pincel mostradas por ferramenta (fase 5). Grade personalizada não quadrada. Limites de camadas×quadros ao abrir `.pxa` (fase 4). Timeline, quadros, onion skin e prévia (fase 3).
