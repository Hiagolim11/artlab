# ArtLab — Fase 5: Temas e efeitos — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O programa inteiro em pixel art dark fantasy com dois temas trocáveis na hora (Cripta de Pedra, padrão, e Grimório Sangrento), fontes pixeladas incluídas, ícones de ferramentas em pixel art, títulos de painel temáticos, ferramenta e quadro ativos pulsando, e uma camada de efeitos animados (~30 fps) atrás e em volta do canvas com três níveis: Completos, Reduzidos e Desligados.

**Architecture:** Cada tema é um pacote de dados (`theme.json` + `style.qss` + imagens PNG) embutido no executável por `qt_add_resources`; temas extras podem ser colocados na pasta do usuário. As imagens saem de um gerador determinístico em Python/Pillow (`tools/gen_theme_assets.py`), cujos PNGs ficam versionados. `Theme` carrega e valida um pacote; `Backdrop` pinta fundo e efeitos (só fora do sprite) em função do tempo e do nível; `ThemeManager` aplica folha de estilo, paleta e fonte ao app, salva a escolha e é o relógio dos efeitos. A UI ganha `DockTitleBar`, `LogoWidget`, `PulseOverlay` e `PreferencesDialog`; `CanvasView` pinta o fundo pelo `Backdrop` e repinta por tick só a região fora do sprite.

**Tech Stack:** C++20, Qt 6.8.3 (Core, Gui, Widgets, Test), CMake + Ninja, GitHub Actions; Python 3 + Pillow só para regenerar as imagens (não entra no build).

**Spec:** `docs/superpowers/specs/2026-12-16-artlab-design.md` (seção 5.10, anti-objetivos da seção 2, seção 9). Mockups aprovados: canvas "ArtLab — temas dark fantasy". Base: fase 4 no `main`.

## Global Constraints

- Tudo das fases 1–4 continua valendo (C++20, Qt ≥ 6.5, `artlab_core` sem QtWidgets, pt-BR por `tr()`, layout salvo, gravação segura).
- Dois temas, mesmos nomes e descrições em todo lugar: **"Cripta de Pedra"** — "Pedra, tochas tremulando, brasas e correntes." (id `cripta`, **padrão**) e **"Grimório Sangrento"** — "Couro, ouro, velas, runas e sangue escorrendo." (id `grimorio`).
- Efeitos: **Completos** (padrão) — "Tochas, brasas, sangue, velas e brilhos animados."; **Reduzidos** — "Só brilhos suaves, sem partículas."; **Desligados** — "Interface parada, mesmo visual."
- Troca de tema e de nível de efeitos vale na hora, sem reiniciar. `QSettings`: `aparencia/tema` (padrão `cripta`) e `aparencia/efeitos` (`completos`/`reduzidos`/`desligados`, padrão `completos`).
- Efeitos só na moldura: **nunca** pintam dentro do retângulo do sprite nem mudam as cores do desenho. Grade, onion skin, seleção e eixos são do editor, não efeitos.
- Relógio de efeitos a **33 ms (~30 fps)**; parado quando a janela está minimizada ou escondida e quando os efeitos estão Desligados. Um tick repinta só a região fora do sprite (o traço não fica mais lento).
- Pixel art nunca borrada: fundo, molduras e efeitos sem `SmoothPixmapTransform`; ícones com versão `@2x`.
- Fontes OFL incluídas com as licenças: **Jacquard 24** (títulos da Cripta), **Jacquarda Bastarda 9** (títulos do Grimório), **Pixelify Sans** (texto, 15 px).
- Cores (do mockup aprovado), chaves obrigatórias de todo tema:

| chave | Cripta | Grimório |
|---|---|---|
| bg | #0e0c0b | #120809 |
| menu | #171311 | #1a0a0c |
| panel | #2a2420 | #2a1315 |
| panel2 | #1b1715 | #1d0c0e |
| line | #000000 | #8a6a2c |
| edge | #4f443b | #0d0506 |
| hi | #4f443b | #4a2326 |
| text | #ecdfcc | #f0e2cf |
| muted | #ab9d8b | #c4aa90 |
| accent | #f2a43c | #e0434f |
| accent2 | #ffd27a | #e3bd63 |

## Review Focus

1. **Tema salvo que sumiu ou pasta de temas do usuário com pacote quebrado** (JSON inválido, imagem faltando, id repetido): o programa abre na Cripta, os temas válidos carregam e nada trava. → testes na Task 4.
2. **Desenhar com efeitos Completos**: os ticks nunca repintam a área do sprite nem recompõem a imagem, e o traço continua pintando. → testes na Task 5.
3. **Nada para animar** (sprite ampliado cobrindo toda a área, janela minimizada, efeitos Desligados): nenhum repinte por tick e relógio parado. → testes nas Tasks 4, 5 e 8.
4. **`style.qss` de tema do usuário com variável desconhecida**: o tema é recusado com mensagem clara em vez de aplicar uma folha de estilo quebrada. → teste na Task 2.
5. **Escala de tela fracionária (125%, 150%)**: fundo e efeitos continuam sem cores misturadas (vizinho mais próximo). → teste na Task 3.

---

## Estrutura de arquivos

```
tools/gen_theme_assets.py     gerador determinístico das imagens (Python 3 + Pillow); --check compara
resources/
  fonts/                      PixelifySans[wght].ttf, Jacquard24-Regular.ttf, JacquardaBastarda9-Regular.ttf,
                              OFL-PixelifySans.txt, OFL-Jacquard24.txt, OFL-JacquardaBastarda9.txt
  themes/cripta/              theme.json, style.qss, backdrop.png, panel.png, title.png, button.png, skull.png,
                              icons/<ferramenta>.png e icons/<ferramenta>@2x.png
  themes/grimorio/            os mesmos arquivos
src/ui/
  CMakeLists.txt              (modificado) qt_add_resources(artlab_ui ...)
  Fonts.h/.cpp                registro das fontes embutidas
  Theme.h/.cpp                pacote de tema: carregar, validar, folha de estilo, paleta
  Effects.h/.cpp              Backdrop: fundo + efeitos por tempo e nível
  ThemeManager.h/.cpp         tema atual, nível, QSettings, aplicação no app, relógio
  ThemeWidgets.h/.cpp         DockTitleBar, LogoWidget, PulseOverlay, pulseIntensity()
  PreferencesDialog.h/.cpp    ThemeCard + diálogo Preferências (Aparência)
  CanvasView.h/.cpp           (modificado) fundo temático, ticks fora do sprite, paintEvent por região
  TimelinePanel.h/.cpp PreviewPanel.cpp (modificados) cores da paleta do app, pulso do quadro atual
  MainWindow.h/.cpp           (modificado) Ver › Tema/Efeitos, Preferências, botão "Tema: …", logo, ícones, títulos
tests/
  tst_themeassets.cpp tst_theme.cpp tst_effects.cpp tst_thememanager.cpp tst_themewidgets.cpp
  tst_preferencesdialog.cpp   (modificados) tst_canvasview.cpp tst_timelinepanel.cpp tst_mainwindow.cpp
```

Testes novos entram em `tests/CMakeLists.txt` com `artlab_add_test(<nome> UI)`.

---

### Task 1: Gerador de pixel art, fontes e recursos

**Files:**
- Create: `tools/gen_theme_assets.py`, `resources/fonts/*`, `resources/themes/{cripta,grimorio}/*.png` e `icons/*`
- Create: `src/ui/Fonts.h/.cpp`; Modify: `src/ui/CMakeLists.txt`
- Test: `tests/tst_themeassets.cpp`

**Interfaces:**
- Produces:
```cpp
// Fonts.h — registra as fontes embutidas uma vez por processo; devolve as famílias (chamadas seguintes devolvem a mesma lista).
QStringList registerBundledFonts();
```
- Recursos (prefixo `/`): `:/fonts/<arquivo>`, `:/themes/<id>/<arquivo>`. Chaves de ferramenta (nomes dos ícones): `pencil eraser bucket line rectangle ellipse select move eyedropper`.

Gerador: cada ícone e a caveira são desenhos em texto (uma linha por linha de pixels; cada caractere é um papel: `.` transparente, `o` contorno, `m` metal, `w` madeira, `a` destaque, `l` luz…), e cada tema mapeia papéis em cores. Fundo, painel, placa e botão são procedurais com semente fixa (`random.Random(<id do tema>)`). Tudo é desenhado em "pixel de arte" e ampliado 2× (vizinho mais próximo) ao salvar; `@2x` = 4×. Tamanhos finais:

| arquivo | Cripta | Grimório | conteúdo |
|---|---|---|---|
| backdrop.png | 128×64 | 128×128 | tijolos 64×32 em fileiras deslocadas (#151210–#211c18, juntas #0c0a09) / couro escuro com granulado |
| panel.png (9-slice 12) | 48×48 | 48×48 | bloco de pedra em relevo com rebites nos 4 cantos / couro com cantoneiras douradas |
| title.png (9-slice 12) | 48×32 | 48×32 | placa entalhada / faixa de couro com filete dourado |
| button.png (9-slice 6) | 24×24 | 24×24 | botão de pedra / botão de couro |
| skull.png | 20×20 | 20×20 | caveira (10×10 de arte) |
| icons/<chave>.png, @2x | 32×32, 64×64 | 32×32, 64×64 | ícones 16×16 de arte, cantos transparentes |

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void fontsRegister()          { /* contém "Pixelify Sans", "Jacquard 24", "Jacquarda Bastarda 9"; 2ª chamada == 1ª */ }
void fontLicensesBundled()    { /* :/fonts/OFL-PixelifySans.txt, OFL-Jacquard24.txt, OFL-JacquardaBastarda9.txt existem e contêm "SIL Open Font License" */ }
void themeImages_data/()      { /* (tema, arquivo, tamanho) da tabela acima, para cripta e grimorio, inclusive os 9 ícones e @2x */ }
void themeImages()            { /* QImage(":/themes/<id>/<arquivo>") não nula e do tamanho esperado */ }
void iconsHaveTransparentCorners() { /* pixel (0,0) de cada ícone tem alfa 0 */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`Fonts.h` não existe).
- [ ] **Step 3: Implementar** — baixar as fontes e licenças de `https://raw.githubusercontent.com/google/fonts/main/ofl/` (`pixelifysans/PixelifySans[wght].ttf`, `jacquard24/Jacquard24-Regular.ttf`, `jacquardabastarda9/JacquardaBastarda9-Regular.ttf` e o `OFL.txt` de cada pasta, renomeado como na estrutura); escrever o gerador e rodar `python3 tools/gen_theme_assets.py resources/themes`; `qt_add_resources(artlab_ui "artlab_resources" PREFIX "/" BASE ${PROJECT_SOURCE_DIR}/resources FILES ...)`; `registerBundledFonts()` com `QFontDatabase::addApplicationFont`.
- [ ] **Step 4: Rodar e ver passar** — `python3 tools/gen_theme_assets.py resources/themes --check` → Expected: `sem diferenças`; `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Theme assets: pixel art generator, bundled OFL fonts and resources"`

---

### Task 2: Pacote de tema

**Files:**
- Create: `src/ui/Theme.h/.cpp`, `resources/themes/{cripta,grimorio}/theme.json` e `style.qss`
- Test: `tests/tst_theme.cpp`

**Interfaces:**
- Consumes: recursos da Task 1.
- Produces:
```cpp
enum class EffectsLevel { Off, Reduced, Full };
QString effectsLevelKey(EffectsLevel);                          // "desligados" "reduzidos" "completos"
std::optional<EffectsLevel> effectsLevelFromKey(const QString&);
struct EffectSpec { QString type; QJsonObject params; };
struct Theme {
    QString id, name, description, dir;   // dir: ":/themes/cripta" ou caminho absoluto, sem barra final
    QHash<QString, QColor> colors;
    QString headFont, textFont; int headSize = 24, textSize = 15;
    QString styleSheetTemplate;            // style.qss cru
    QImage backdrop;                       // ladrilho do fundo
    int panelSlice = 12, titleSlice = 12;
    bool titleIcon = false;                // caveira antes do título dos painéis
    QColor titleInitial;                   // inválida = primeira letra na cor do texto
    QList<EffectSpec> effects;             // na ordem de pintura
    QColor color(const QString& key) const;   // chave ausente → #ff00ff
    QString path(const QString& file) const;  // dir + "/" + file
};
const QStringList& requiredColorKeys();    // bg menu panel panel2 line edge hi text muted accent accent2
const QStringList& toolIconKeys();         // pencil eraser bucket line rectangle ellipse select move eyedropper
std::optional<Theme> loadTheme(const QString& dir, QString* error);
QString renderStyleSheet(const Theme&);    // troca as variáveis @{...}
QPalette themePalette(const Theme&);
```
`theme.json`: `{"format":1,"id","name","description","colors":{…},"fonts":{"head","headSize","text","textSize"},"panelSlice","titleSlice","titleIcon","titleInitial","effects":[{"type":…,…}]}`. Valores dos temas embutidos: Cripta — head `Jacquard 24`/24, `titleIcon` true, `titleInitial` ""; Grimório — head `Jacquarda Bastarda 9`/18, `titleIcon` false, `titleInitial` `#e0434f`; ambos text `Pixelify Sans`/15. Efeitos (ordem de pintura; parâmetros na Task 3):
Cripta `moss, cobweb, chain{x:0.12,length:140}, chain{x:0.88,length:110}, torch{x:0.06,y:0.32}, torch{x:0.94,y:0.32}, embers{count:14}`;
Grimório `blood{count:7}, ribbon{x:0.9}, goldFrame{margin:10}, runes{count:12}, candles{x:0.06,y:0.85,count:3}, candles{x:0.94,y:0.85,count:2}`.

Variáveis do `style.qss`: `@{<chave de cor>}` → `#rrggbb`, `@{dir}` → `dir`, `@{head}`/`@{text}` → família entre aspas duplas, `@{headSize}`/`@{textSize}` → número, `@{panelSlice}`/`@{titleSlice}` → número. A folha estiliza janela, menus, barra de status, docks (`QWidget[artlabPanel="true"]` com `border-image` 9-slice `repeat`), botões (`button.png`), campos, listas, abas, barras de rolagem, dicas e a ferramenta marcada (borda `@{accent}`).

Erros (pt-BR): `Não foi possível ler "%1".` (theme.json ausente), `theme.json inválido: %1`, `Formato de tema não suportado (%1).`, `Identificador de tema inválido.` (id fora de `[a-z0-9-]+`), `Falta o campo "%1".` (id, name), `Falta a cor "%1".`, `Cor inválida em "%1".`, `Falta a imagem "%1".` (backdrop.png, panel.png, title.png, button.png, skull.png, icons/<chave>.png), `Variável desconhecida @{%1} em style.qss.`

Paleta: Window=panel, WindowText=text, Base=panel2, AlternateBase=menu, Text=text, Button=panel, ButtonText=text, Highlight=accent, HighlightedText=bg, BrightText=accent2, Link=accent2, PlaceholderText=muted, ToolTipBase=menu, ToolTipText=text, Light=Midlight=hi, Mid=Dark=edge, Shadow=line; grupo Disabled: WindowText, Text e ButtonText = muted.

- [ ] **Step 1: Escrever os testes que falham** (helper de teste copia `:/themes/<id>` para um `QTemporaryDir` para editar)

```cpp
void builtInCriptaLoads()      { /* nome, descrição exatos; accent #f2a43c; headFont "Jacquard 24"; titleIcon; tipos dos efeitos na ordem acima */ }
void builtInGrimorioLoads()    { /* "Grimório Sangrento"; accent #e0434f; headFont "Jacquarda Bastarda 9", 18; titleInitial #e0434f */ }
void missingColorFails()       { /* remove "accent" → nullopt, erro "Falta a cor \"accent\"." */ }
void invalidColorFails()       { /* "accent":"azul" → "Cor inválida em \"accent\"." */ }
void missingImageFails()       { /* apaga icons/pencil.png → "Falta a imagem \"icons/pencil.png\"." */ }
void badJsonFormatAndId()      { /* JSON quebrado → começa com "theme.json inválido"; format 2 → "Formato de tema não suportado (2)."; id "Meu Tema" → "Identificador de tema inválido." */ }
void unknownVariableFails()    { /* style.qss com @{nada} → "Variável desconhecida @{nada} em style.qss." */ }
void styleSheetSubstitutes()   { /* contém "#f2a43c", ":/themes/cripta/panel.png", "\"Pixelify Sans\""; não contém "@{" */ }
void paletteFromColors()       { /* Highlight == accent, Window == panel, Disabled Text == muted */ }
void effectsLevelKeys()        { /* ida e volta das 3 chaves; "turbo" → nullopt */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`Theme.h` não existe).
- [ ] **Step 3: Implementar** `Theme` e escrever os dois `theme.json` e `style.qss` (cores da tabela das Global Constraints).
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Theme packages: loading, validation, style sheet and palette"`

---

### Task 3: Fundo e efeitos (`Backdrop`)

**Files:**
- Create: `src/ui/Effects.h/.cpp`
- Test: `tests/tst_effects.cpp`

**Interfaces:**
- Consumes: `Theme`, `EffectSpec`, `EffectsLevel` (Task 2).
- Produces:
```cpp
bool isKnownEffect(const QString& type);   // moss cobweb chain torch embers goldFrame runes blood ribbon candles
class Backdrop {
public:
    void setTheme(const Theme& theme);      // cópia; tipos desconhecidos são ignorados (qWarning)
    void clearTheme();                      // fundo liso #202020
    bool hasTheme() const;
    void setLevel(EffectsLevel level);
    EffectsLevel level() const;
    bool animates() const;                  // algum efeito muda com o tempo neste nível
    // Pinta fundo (ladrilho alinhado à origem de `area`) e efeitos em `area`, recortado fora de `sprite`, no instante t (s).
    void paint(QPainter& p, const QRect& area, const QRectF& sprite, double t) const;
};
```
Efeitos (todos desenhados em blocos de pixel de 2 px, sem suavização, com aleatoriedade por hash inteiro do índice — mesmo `t`, mesma imagem):

| tipo | parâmetros (padrão) | classe | o que faz |
|---|---|---|---|
| moss | — | estático | musgo #2f4a2a na base e nos cantos inferiores |
| cobweb | — | estático | teias nos dois cantos superiores |
| chain | x (0.5), length (120) | movimento | corrente pendurada do topo, balança ±2,5° em 3,2 s |
| torch | x, y (0.5) | brilho | suporte + chama #ff7a1a/#ffb347 trocando a cada 0,2 s; luz radial pulsando em 1,6 s |
| embers | count (14) | partícula | brasas sobem do chão em 4,5 s, x e fase por hash |
| goldFrame | margin (10) | brilho | moldura dourada (`accent2`/`line`) em volta do sprite; cantos cintilam em 2,4 s |
| runes | count (12) | brilho | fileira de runas vermelhas acima e abaixo da moldura, brilho com fase por runa |
| blood | count (7) | estático + partícula | escorridos do topo (estáticos); gota cai de cada um a cada 3 s |
| ribbon | x (0.9) | estático | fita marcadora vermelha pendurada do topo |
| candles | x, y, count (3) | brilho | grupo de velas com chama tremulando |

Níveis: **Desligados** pinta tudo como em t = 0 e esconde partículas; **Reduzidos** anima só os brilhos (sem partículas, correntes paradas); **Completos** anima tudo. `animates()` = nível ≠ Desligados e existe efeito de brilho, movimento ou partícula ativo nesse nível. O fundo e os efeitos estáticos ficam num cache (refeito quando área, sprite, tema ou nível mudam).

- [ ] **Step 1: Escrever os testes que falham** (imagens ARGB32 600×400, sprite em (200,120,200,160); "tema só com X" = Cripta carregada com `effects` trocado)

```cpp
void plainBackdrop()              { /* sem tema: todo pixel #202020 */ }
void neverPaintsInsideSprite()    { /* imagem cheia de #123456; Cripta e Grimório, Completos, t=1.3 → todo pixel do sprite continua #123456 */ }
void sameTimeSameImage()          { /* dois paint em t=2.0 → imagens iguais */ }
void fullAnimates()               { /* Cripta Completos: t=0 ≠ t=0.5; animates() */ }
void offIsFrozen()                { /* Desligados: t=0 == t=3.7; !animates() */ }
void reducedHasNoParticles()      { /* tema só com embers, Reduzidos t=1.0 == tema sem efeitos; !animates() */ }
void reducedStillGlows()          { /* tema só com torch, Reduzidos: t=0 ≠ t=0.8; animates() */ }
void unknownEffectIgnored()       { /* effects [{"type":"dragao"}] → igual a sem efeitos */ }
void spriteCoveringAreaPaintsNothing() { /* sprite ⊇ área → imagem intacta */ }
void fractionalDprHasNoBlend()    { /* QImage com devicePixelRatio 1.5, tema sem efeitos: toda cor da imagem existe no ladrilho backdrop.png */ }
void paintIsFast()                { /* 1000×650, Completos, média de 30 paint < 8 ms; QSKIP com QLibraryInfo::isDebugBuild() */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`Effects.h` não existe).
- [ ] **Step 3: Implementar** `Backdrop` e os dez efeitos.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Backdrop: themed background and animated effects by level"`

---

### Task 4: `ThemeManager`

**Files:**
- Create: `src/ui/ThemeManager.h/.cpp`
- Test: `tests/tst_thememanager.cpp`

**Interfaces:**
- Consumes: `loadTheme`, `renderStyleSheet`, `themePalette`, `effectsLevelKey/FromKey` (Task 2), `registerBundledFonts` (Task 1).
- Produces:
```cpp
class ThemeManager : public QObject {
    Q_OBJECT
public:
    // Registra as fontes, carrega os temas embutidos e os da pasta do usuário e aplica o tema salvo.
    explicit ThemeManager(QObject* parent = nullptr, const QString& userDir = defaultUserDir());
    static QString defaultUserDir();             // AppLocalDataLocation + "/temas"
    QList<const Theme*> themes() const;          // cripta, grimorio, depois os do usuário por nome
    const Theme& current() const;
    bool setTheme(const QString& id);            // aplica e salva; false (sem mudar nada) se não existe
    EffectsLevel effectsLevel() const;
    void setEffectsLevel(EffectsLevel level);    // salva
    void setPaused(bool paused);                 // janela minimizada ou escondida
    bool clockRunning() const;                   // nível ≠ Desligados e não pausado
    QStringList loadErrors() const;              // "<pasta>: <erro>" de cada tema do usuário recusado
signals:
    void themeChanged(const Theme& theme);
    void effectsLevelChanged(EffectsLevel level);
    void tick(double seconds);                   // a cada 33 ms enquanto o relógio corre; segundos desde a criação
};
```
Aplicar = `qApp->setStyleSheet(renderStyleSheet)`, `QApplication::setPalette(themePalette)`, `QApplication::setFont(QFont(textFont))` com `setPixelSize(textSize)`. Tema do usuário com id de um tema já carregado é recusado: `Já existe um tema com o identificador "%1".` Sinais só quando o valor muda.

- [ ] **Step 1: Escrever os testes que falham** (`QStandardPaths::setTestModeEnabled(true)`; `init()` limpa `QSettings` e usa um `QTemporaryDir` como pasta do usuário)

```cpp
void defaultsToCripta()            { /* id cripta, Completos; qApp->styleSheet() contém "#f2a43c"; palette highlight == #f2a43c; font family "Pixelify Sans" */ }
void setThemeAppliesAndPersists()  { /* setTheme("grimorio") → true, themeChanged 1×, styleSheet contém "#e0434f", QSettings "grimorio"; novo manager começa em grimorio */ }
void unknownSavedThemeFallsBack()  { /* "aparencia/tema"="sumiu" → cripta */ }
void setUnknownThemeFails()        { /* false, nenhum sinal, continua cripta */ }
void userThemeLoaded()             { /* cópia do grimorio com id "meu-tema", nome "Meu Tema" → 3 temas, último "Meu Tema"; setTheme("meu-tema") aplica */ }
void brokenUserThemesSkipped()     { /* pasta com JSON quebrado + pasta com id "cripta" + válida → só a válida entra; loadErrors() tem 2 itens com os nomes das pastas */ }
void levelPersists()               { /* setEffectsLevel(Reduced) → "reduzidos", sinal 1×; novo manager lê Reduced; "turbo" salvo → Completos */ }
void clockRunsOnlyWhenNeeded()     { /* Completos → roda; Desligados → parado; Reduzidos+pausado → parado; despausar → roda */ }
void tickAdvances()                { /* QSignalSpy(tick) espera 300 ms → ≥ 2 sinais com segundos crescentes; Desligados → nenhum em 150 ms */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`ThemeManager.h` não existe).
- [ ] **Step 3: Implementar** `ThemeManager`.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "ThemeManager: apply, persist, user themes and effects clock"`

---

### Task 5: Canvas com fundo temático

**Files:**
- Modify: `src/ui/CanvasView.h/.cpp`
- Test: `tests/tst_canvasview.cpp`

**Interfaces:**
- Consumes: `Backdrop` (Task 3), `Theme`, `EffectsLevel`.
- Produces:
```cpp
// CanvasView
void setTheme(const Theme& theme);      // fundo e efeitos do tema; repinta
void setEffectsLevel(EffectsLevel level);
public slots:
void advanceEffects(double seconds);    // update(região fora do sprite) se o fundo anima; senão nada
```
`paintEvent` passa a usar `ev->region()`: o `Backdrop` pinta a região menos o sprite; xadrez, onion, composição, grade e eixos só quando a região toca o retângulo do sprite (sem chamar `composite()` caso contrário). Sem tema, o fundo continua #202020.

- [ ] **Step 1: Escrever os testes que falham** (canvas 400×300 visível, sprite 16×16 com zoom 10 centrado; filtro de eventos guarda a região de cada `QEvent::Paint`)

```cpp
void effectsTickNeverRepaintsSprite()  { /* Cripta Completos; advanceEffects(0.5) → ≥ 1 paint e nenhuma região toca o retângulo do sprite */ }
void tickWithSpriteCoveringViewIsNoop(){ /* zoom 64 → advanceEffects → nenhum paint */ }
void offLevelIgnoresTicks()            { /* Desligados → advanceEffects → nenhum paint */ }
void themeOutsideSpriteOnly()          { /* sprite pintado de vermelho; grab: pixel (2,2) ≠ #202020; todo pixel do sprite continua vermelho */ }
void strokeWhileEffectsRun()           { /* Completos, ticks a 33 ms; traço de lápis com o mouse pinta os pixels esperados */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`setTheme` não existe).
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Canvas: themed backdrop, effect ticks repaint only outside the sprite"`

---

### Task 6: Peças temáticas da janela

**Files:**
- Create: `src/ui/ThemeWidgets.h/.cpp`
- Modify: `src/ui/TimelinePanel.h/.cpp`, `src/ui/PreviewPanel.cpp`
- Test: `tests/tst_themewidgets.cpp`, `tests/tst_timelinepanel.cpp`

**Interfaces:**
- Consumes: `Theme`, `EffectsLevel`.
- Produces:
```cpp
qreal pulseIntensity(double seconds, EffectsLevel level); // Desligados → 1; senão 0.55 + 0.45·(0.5 + 0.5·sin(2π·t/1.6))
class DockTitleBar : public QWidget {        // placa (title.png 9-slice), caveira opcional, título na fonte de título,
public:                                       // primeira letra em titleInitial; filhos "floatButton" e "closeButton"
    explicit DockTitleBar(QDockWidget* dock);
    void setTheme(const Theme& theme);
    QSize sizeHint() const override;          // altura max(28, headSize + 10)
};
class LogoWidget : public QWidget {          // caveira entre duas tochas + "ArtLab" em accent2 com brilho, fonte de título
public:
    explicit LogoWidget(QWidget* parent = nullptr);
    void setTheme(const Theme& theme);
    QSize sizeHint() const override;
};
class PulseOverlay : public QWidget {        // borda brilhante sobre o alvo; transparente ao mouse
public:
    explicit PulseOverlay(QWidget* parent);
    void setTarget(QWidget* target);          // segue a geometria do alvo (ajustada 2 px para fora); nullptr esconde
    QWidget* target() const;
    void setColor(const QColor& color);
    void setIntensity(qreal intensity);       // 0–1, limitado
    qreal intensity() const;
};
// TimelinePanel
void setPulse(qreal intensity);               // brilho do quadro atual (cabeçalho e marcador), 0–1
```
O título do dock não usa os botões nativos: clicar e arrastar o título (eventos ignorados pelo `DockTitleBar`) move o dock, duplo clique solta. `TimelinePanel` e `PreviewPanel` trocam as cores fixas pela paleta: fundo da grade = Base, células = Window, linhas = Mid, cabeçalho = AlternateBase, texto = Text, camada/quadro selecionados = Highlight escurecido, quadro atual = Highlight com o pulso; fundo da prévia = Base.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void pulseIntensityRange()        { /* Desligados → 1.0; Completos t=0 → 0.775; 200 valores entre 0.55 e 1 */ }
void titleInitialInThemeColor()   { /* dock "Paleta", Grimório: grab tem pixel ~#e0434f (distância < 24) no primeiro terço; Cripta: nenhum */ }
void titleShowsSkullOnlyInCripta(){ /* Cripta: grab tem a cor de contorno da caveira na área à esquerda; Grimório não */ }
void titleButtonsWork()           { /* floatButton → dock flutua; closeButton → dock escondido */ }
void logoPaintsName()             { /* sizeHint largura > 80; grab tem pixel ~accent2 */ }
void pulseFollowsTarget()         { /* alvo move/redimensiona → overlay geometry == alvo.adjusted(-2,-2,2,2); WA_TransparentForMouseEvents; setTarget(nullptr) esconde */ }
// tst_timelinepanel
void currentFrameUsesHighlight()  { /* QPalette Highlight #e0434f no painel, setPulse(1) → cabeçalho do quadro atual tem pixel #e0434f */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`ThemeWidgets.h` não existe).
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Themed dock titles, logo, active pulse; panels follow the palette"`

---

### Task 7: Preferências › Aparência

**Files:**
- Create: `src/ui/PreferencesDialog.h/.cpp`
- Test: `tests/tst_preferencesdialog.cpp`

**Interfaces:**
- Consumes: `ThemeManager` (Task 4), `Backdrop` (Task 3) para a prévia do cartão.
- Produces:
```cpp
class ThemeCard : public QAbstractButton {   // prévia (fundo do tema, painel, destaque), nome, descrição, selo "Em uso"
public:
    explicit ThemeCard(const Theme& theme, QWidget* parent = nullptr); // checkable; objectName "card-<id>"
    QString themeId() const;
    void setInUse(bool inUse);
    bool inUse() const;
    QSize sizeHint() const override;          // 300×150
};
class PreferencesDialog : public QDialog {
public:
    explicit PreferencesDialog(ThemeManager* themes, QWidget* parent = nullptr);
    QString selectedTheme() const;
    EffectsLevel selectedLevel() const;
    // "Aplicar" grava tema e nível no ThemeManager e fecha; "Cancelar" fecha sem mudar nada.
};
```
Título "Preferências"; seção "Aparência" com "Tema" (um cartão por tema, exclusivos; marcado = tema atual; "Em uso" só no atual), a nota "Troca na hora, sem reiniciar. Também em Ver › Tema.", e "Efeitos visuais" com rádios `effectsFull`/`effectsReduced`/`effectsOff` ("Completos", "Reduzidos", "Desligados") e as descrições das Global Constraints; botões "Aplicar" (OK) e "Cancelar".

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void reflectsCurrentState()     { /* manager em grimorio/Reduzidos → card-grimorio marcado e inUse; card-cripta !inUse; effectsReduced marcado */ }
void applyChangesThemeAndLevel(){ /* clica card-grimorio e effectsOff, clica "Aplicar" → manager grimorio, Desligados; resultado Accepted */ }
void cancelChangesNothing()     { /* clica card-grimorio, "Cancelar" → continua cripta e Completos */ }
void textsMatchSpec()           { /* nomes, descrições dos temas e dos efeitos e a nota exatamente como no spec */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`PreferencesDialog.h` não existe).
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "Preferences dialog with theme cards and effects level"`

---

### Task 8: Janela com temas e efeitos

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`
- Test: `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: tudo acima.
- Produces:
```cpp
// MainWindow
ThemeManager* themes() const;
std::function<int(PreferencesDialog& dialog)> execPreferences; // padrão: dialog.exec()
protected: void changeEvent(QEvent*) override; void showEvent(QShowEvent*) override; void hideEvent(QHideEvent*) override;
```
- **Ver › Tema** (um item marcável por tema, exclusivos, `objectName` "theme-<id>") e **Ver › Efeitos** ("Completos", "Reduzidos", "Desligados", `objectName` "effects-<chave>").
- **Editar › Preferências…** (Ctrl+,) abre `PreferencesDialog` por `execPreferences`.
- Botão "Tema: <nome>" (`objectName` "themeButton", menu com os temas) no canto direito da barra de menus; `LogoWidget` no canto esquerdo.
- Ferramentas: ícones do tema (`icons/<chave>.png`), só ícone, 32×32; dicas e atalhos iguais.
- Os cinco docks com `DockTitleBar`; painéis com a propriedade `artlabPanel` = true.
- `PulseOverlay` sobre o botão da ferramenta ativa (segue `toolChanged`), cor = accent.
- `tick` → `canvas->advanceEffects`, intensidade do pulso da ferramenta e `timeline->setPulse`; com Desligados, pulso fixo em 1.
- Pausa: minimizada ou escondida → `setPaused(true)`; voltou → `setPaused(false)`.
- Trocar tema atualiza canvas, títulos, logo, ícones, botão, cor do pulso e o item marcado nos menus.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void themeMenuSwitchesAndPersists() { /* aciona theme-grimorio → current grimorio; themeButton "Tema: Grimório Sangrento"; QSettings "grimorio"; theme-grimorio marcado */ }
void themeButtonListsThemes()       { /* menu do themeButton tem "Cripta de Pedra" e "Grimório Sangrento" */ }
void effectsMenuSetsLevel()         { /* aciona effects-desligados → Desligados, clockRunning false, item marcado */ }
void preferencesApplies()           { /* execPreferences clica card-grimorio + "Aplicar" → grimorio; Ctrl+, aciona o mesmo */ }
void toolActionsHaveThemeIcons()    { /* 9 ícones não nulos; trocar tema muda o cacheKey */ }
void docksHaveThemedTitleBars()     { /* os 5 docks com titleBarWidget DockTitleBar */ }
void pulseFollowsActiveTool()       { /* canvas setTool(Eraser) → overlay target == widgetForAction(Borracha) */ }
void minimizePausesEffects()        { /* setWindowState(Minimized) → clockRunning false; Normal → true */ }
void screenshotThemes()             { /* com ARTLAB_SCREENSHOT_DIR: grava cripta.png e grimorio.png 1280×800; senão QSKIP */ }
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --build --preset dev` → Expected: falha de compilação (`themes()` não existe).
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`; capturas dos dois temas conferidas a olho contra o mockup.
- [ ] **Step 5: Commit e CI** — `git commit -m "UI: themes, effects levels, preferences and themed chrome"`; push; CI verde em `ubuntu-24.04` e `windows-2022`.

---

## Fora desta fase (vai para as próximas)

Zip do Windows com `windeployqt`, AppImage, release por tag e workflow pronto para o Mac (fase 6). Abas Geral, Atalhos e Exportação das Preferências, editor de temas dentro do programa e tradução para inglês (fora da v1).
