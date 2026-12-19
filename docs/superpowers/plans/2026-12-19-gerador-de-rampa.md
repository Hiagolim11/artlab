# Gerador de rampa Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** diálogo que gera uma rampa de cores com hue shifting e a adiciona à paleta.

**Architecture:** núcleo `src/core/ColorRamp.h/.cpp` (cálculo em HSL) + `addPaletteColors` em PaletteOps; diálogo
`src/ui/RampDialog`, ação no menu Imagem, botão no PalettePanel, gancho `askRamp` na MainWindow.

**Tech Stack:** C++20, Qt 6 Widgets, QtTest.

**Spec:** `docs/superpowers/specs/2026-12-19-gerador-de-rampa-design.md`

## Global Constraints
- Padrões: 5 cores, giro 20°, saturação 10%, faixa 70%. Limites: 2–16, 0–90°, 0–50%, 20–95%.
- Texto do passo "Adicionar rampa"; no máximo kMaxPaletteColors (256) cores.

## Review Focus
- Paleta quase cheia: entram só as que cabem e o status diz isso (Task 2).
- Todas as cores já na paleta: nenhum passo de desfazer, status explica (Task 1/2).
- Cor base preta ou branca: rampa ainda tem `count` cores e não estoura os limites (Task 1).
- Matiz perto de 240° ou 60°: não passa do alvo (Task 1).
- Modo toque: sem o botão no painel, mas a ação do menu funciona (Task 2).

---

### Task 1: Rampa no núcleo

**Files:** Create `src/core/ColorRamp.h/.cpp`, `tests/tst_colorramp.cpp`; Modify `src/core/PaletteOps.h/.cpp`,
`src/core/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_paletteops.cpp` (ou o teste de PaletteOps existente)

**Interfaces:**
- Produces:
  - `struct RampOptions { QRgb base = qRgb(0xC0,0x3A,0x3A); int count = 5; int hueShift = 20; int saturationLoss = 10; int lightnessRange = 70; operator== = default; };`
  - `QList<QRgb> colorRamp(const RampOptions&)` — do escuro ao claro, `count` limitado a 2–16, cores opacas.
  - `int addPaletteColors(Document&, const QList<QRgb>& colors, const QString& text)` — acrescenta as que não estão na
    paleta (nem repetidas na lista), até 256; devolve quantas entraram; 0 = nenhum passo.

- [ ] **Step 1: Testes que falham**
  - tst_colorramp `baseInTheMiddle`: base qRgb(200,60,60), 5 cores → índice 2 é a base; 4 cores → tamanho 4.
  - `lightnessRises`: luminosidade estritamente crescente; base preta e branca → ainda 5 cores, crescente ou igual.
  - `hueShiftsCoolAndWarm`: base vermelha pura (h=0), giro 30 → ponta escura h≈330, ponta clara h≈30 (±1).
  - `hueStopsAtTarget`: base h=235 (azul), giro 30 → ponta escura h≈240 (não passa).
  - `grayStaysGray`: base qRgb(128,128,128) → todas com r == g == b.
  - `countClamped`: count 1 → 2 cores; 40 → 16.
  - PaletteOps `addPaletteColorsSkipsExisting`: paleta [A]; adicionar [A, B, B, C] → devolve 2, paleta [A, B, C], 1 passo
    "Adicionar rampa"; adicionar [A] → 0, nenhum passo; paleta com 255 cores + [X, Y] → 1.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: color ramps with hue shifting".

### Task 2: Diálogo, menu e painel

**Files:** Create `src/ui/RampDialog.h/.cpp`, `tests/tst_rampdialog.cpp`; Modify `src/ui/CMakeLists.txt`,
`src/ui/PalettePanel.h/.cpp`, `src/ui/MainWindow.h/.cpp`, `README.md`, `tests/CMakeLists.txt`, `tests/tst_palettepanel.cpp`,
`tests/tst_mainwindow.cpp`

**Interfaces:** Consumes Task 1. Produces `RampDialog(const RampOptions& initial, QWidget*)` com `options()`;
objectNames `rampBase`, `rampCount`, `rampHue`, `rampSaturation`, `rampLightness`, `rampPreview`; sinal
`PalettePanel::rampRequested()`; botão `rampButton` ("Rampa…"); gancho `MainWindow::askRamp(QRgb base)` →
`std::optional<RampOptions>`; ação "Gerar rampa de cores…" (`color-ramp`) depois de "Trocar cor…".

- [ ] **Step 1: Testes que falham**
  - tst_rampdialog `defaultsAndRanges`: título "Gerar rampa de cores", padrões e limites do Global Constraints, OK "Adicionar".
  - `previewFollowsOptions`: a prévia mostra `colorRamp(options())`; mudar o número para 7 → 7 cores na prévia.
  - tst_palettepanel `rampButtonEmits`: clique em `rampButton` emite `rampRequested`.
  - tst_mainwindow `colorRampAddsToPalette`: gancho devolve opções com 5 cores → a paleta cresce 5 (ou menos se já
    havia), status "5 cores adicionadas à paleta"; desfazer volta; repetir → status "As cores já estão na paleta.";
    o gancho recebe a cor primária; menu Imagem com "Gerar rampa de cores…" depois de "Trocar cor…".
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; captura do diálogo; commit "Window: color ramp generator";
  README seção "Rampa de cores".

## Fechamento
- `ctest --preset dev` verde.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
