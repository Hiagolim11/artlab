# Variações de paleta e paleta ligada Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Variações de paleta nomeadas (trocas de cor) vistas no canvas e na Prévia e exportadas uma por arquivo, e a
opção "Paleta ligada ao desenho" (editar cor da paleta recolore os pixels).

**Architecture:** `PaletteVariant` (core) fica na estrutura do sprite com tags e slices, junto com `paletteLinked`.
`applyPaletteVariant` troca cores de uma imagem; o canvas, a Prévia e `renderExportFrame` a usam só para mostrar e
exportar. `editPaletteColor` concentra a edição de uma cor da paleta (ligada ou não).

**Tech Stack:** C++20, Qt 6 Widgets, Qt Test.

**Spec:** docs/superpowers/specs/2026-12-19-variacoes-paleta-design.md

## Global Constraints
- Troca exata de QRgb (com alfa); alfa 0 nunca troca.
- `kMaxPaletteVariants = 64`; nome vazio vira "Variação N" (N = posição + 1).
- Textos: Imagem › "Variações de paleta…", Imagem › "Paleta ligada ao desenho" (marcável), Ver › "Variação de
  paleta" (submenu: "Original" + nomes), passos "Variações de paleta", "Paleta ligada ao desenho", "Editar cor".
- Exportação: `slime.png` (original) e `slime_<nome>.png` por variação, com `tagFileName` no nome; repetidos `_2`; com
  "Cada tag": `slime_<variação>_<tag>.png`.
- `.pxa`: `"paletteVariants": [{"name", "swaps": [{"from": "#rrggbbaa", "to": "#rrggbbaa"}]}]`, `"paletteLinked": bool`.

## Review Focus
- Paleta ligada com cels ligadas, camadas ocultas e travadas: cada pixel troca uma vez, referência não troca (Task 1).
- Desfazer "Editar cor" ligada volta pixels, paleta e variações juntos (Task 1).
- Desfazer até a variação vista sumir: a visão volta para Original sem quebrar (Task 5).
- "Cada variação" + "Cada tag": nomes certos e sem sobrescrever o original (Tasks 2 e 5).
- `.pxa` com variação malformada (sem nome, swap com cor inválida, não-objeto): só ela some (Task 2).

---

### Task 1: Modelo e operações

**Files:**
- Create: `src/core/PaletteVariants.h/.cpp`
- Modify: `src/core/Sprite.h/.cpp`, `src/core/FrameOps.h/.cpp`, `src/core/PaletteOps.h/.cpp`,
  `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`
- Test: `tests/tst_palettevariants.cpp` (novo), `tests/tst_sprite.cpp`, `tests/tst_frameops.cpp`,
  `tests/tst_paletteops.cpp`

**Interfaces — Produces:**
```cpp
struct ColorSwap { QRgb from = 0; QRgb to = 0; bool operator==(const ColorSwap&) const = default; };
struct PaletteVariant { QString name; std::vector<ColorSwap> swaps; bool operator==(const PaletteVariant&) const = default; };
constexpr int kMaxPaletteVariants = 64;
QRgb variantColor(const PaletteVariant& v, QRgb color);          // a troca, ou a própria cor
PaletteVariant cleanVariant(PaletteVariant v);                    // tira from == to, from repetido (fica o 1º), alfa 0
QImage applyPaletteVariant(const QImage& image, const PaletteVariant& v); // ARGB32; imagem nula volta nula
// Sprite: std::vector<PaletteVariant>& paletteVariants(); bool paletteLinked() / setPaletteLinked(bool);
// SpriteStructure ganha paletteVariants e paletteLinked.
// FrameOps: bool setPaletteVariants(Document&, std::vector<PaletteVariant>, const QString& text);
//           bool setPaletteLinked(Document&, bool on);  // passo "Paleta ligada ao desenho"; false se igual
// PaletteOps: bool editPaletteColor(Document&, int index, QRgb color); // passo "Editar cor"
```
`editPaletteColor`: índice inválido ou cor igual → false. Solta: só a paleta. Ligada: um macro "Editar cor" com um
PaintCommand por cel (camadas que não são referência nem grupo, cels ligadas uma vez só) trocando a cor antiga pela
nova, as variações com `from` = antiga passando a `from` = nova, e a paleta.

- [ ] Testes tst_palettevariants: `applySwapsExactColors` (vermelho→azul; vermelho com alfa 128 fica; transparente
  fica), `cleanDropsNoOpsAndDuplicates`, `variantColorFallsBack`.
- [ ] Testes: tst_sprite `variantsTravelWithStructure` (snapshot, restore, cópia); tst_frameops
  `setPaletteVariantsIsUndoable` (nome vazio → "Variação 2"; 70 → 64; igual → false), `setPaletteLinkedIsUndoable`;
  tst_paletteops `editColorUnlinkedLeavesPixels`, `editColorLinkedRecolors` (duas camadas, uma oculta e travada, uma
  de referência que não muda; quadros 1 e 2 ligados; variação com from = antiga passa para a nova; um desfazer volta
  tudo).
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "Core: palette variants and linked palette".

### Task 2: `.pxa` e exportação

**Files:**
- Modify: `src/core/PxaFormat.cpp`, `src/core/Export.h/.cpp`
- Test: `tests/tst_pxa.cpp`, `tests/tst_export.cpp`

`ExportOptions` ganha `int paletteVariant = -1` (−1 ou inválido = original); `renderExportFrame` aplica a variação.
`QStringList variantExportPaths(const Sprite& sprite, const QString& basePath)`: item 0 = basePath, depois um por
variação (`<base>_<tagFileName(nome)>.<ext>`, repetidos `_2`, `_3`…, comparando sem maiúsculas).

- [ ] Testes: tst_pxa `variantsRoundTrip` (com paletteLinked), `badVariantsSkipped`; tst_export
  `renderUsesVariant` (spritesheet e GIF com a cor trocada), `variantPathsAreUnique` ("Vermelho", "vermelho", "" →
  `x.png`, `x_Vermelho.png`, `x_vermelho_2.png`, `x_Variação_3.png`).
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "IO: palette variants in .pxa and export".

### Task 3: Canvas e Prévia

**Files:**
- Modify: `src/ui/CanvasView.h/.cpp`, `src/ui/PreviewPanel.h/.cpp`
- Test: `tests/tst_canvasview.cpp`, `tests/tst_previewpanel.cpp`

`void setPaletteVariant(int index)` / `int paletteVariant() const` nos dois (−1 = original; índice que deixou de existir
mostra o original). O composto mostrado passa por `applyPaletteVariant`; o conta-gotas continua pegando a cor real.

- [ ] Testes: tst_canvasview `variantChangesDisplayNotPixels` (pixel vermelho aparece azul na tela, a cel continua
  vermelha, conta-gotas devolve vermelho; índice inválido mostra vermelho); tst_previewpanel `previewShowsVariant`.
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "Canvas: palette variant preview".

### Task 4: Diálogos

**Files:**
- Create: `src/ui/PaletteVariantsDialog.h/.cpp`
- Modify: `src/ui/ExportDialog.h/.cpp`, `src/ui/CMakeLists.txt`, `tests/CMakeLists.txt`
- Test: `tests/tst_palettevariantsdialog.cpp` (UI, novo), `tests/tst_exportdialog.cpp`

`PaletteVariantsDialog(const std::vector<PaletteVariant>& variants, const QList<QRgb>& palette, int current,
QWidget* parent = nullptr)`; `std::vector<PaletteVariant> variants() const` (cleanVariant em cada);
`std::function<std::optional<QRgb>(QRgb)> askColor` (padrão: `pickColor`). Título "Variações de paleta".
objectNames: `variantList`, `variantAdd` "Nova", `variantDuplicate` "Duplicar", `variantRemove` "Apagar",
`variantName`, `variantColors` (QTableWidget: coluna 0 a cor da paleta, coluna 1 a da variação; clicar na coluna 1
chama askColor), `variantReset` "Restaurar". "Nova" → "Variação N" sem trocas; "Duplicar" → "<nome> (cópia)".
Paleta vazia: tabela vazia e aviso "A paleta está vazia.".
ExportDialog: combo `paletteCombo` ("Original", "Variação: <nome>"…, "Cada variação num arquivo"), desligado sem
variações; `ExportRequest` ganha `int variant = -1` (`kExportEachVariant = -2`); com uma variação,
`options.paletteVariant` = o índice.

- [ ] Testes: tst_palettevariantsdialog `listsPaletteRows`, `pickingSetsSwap` (askColor devolve azul → swap
  vermelho→azul; Restaurar tira), `addDuplicateRemove`, `nameEditsList`, `emptyPaletteShowsHint`; tst_exportdialog
  `paletteComboChoosesVariant` (escolher "Variação: B" → variant 1 e options.paletteVariant 1; "Cada variação" →
  −2; sem variações o combo fica desligado em "Original").
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "UI: palette variants dialog and export choice".

### Task 5: Na janela

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`, `src/ui/PalettePanel.cpp`, `README.md`
- Test: `tests/tst_mainwindow.cpp`, `tests/tst_palettepanel.cpp`

Gancho `askPaletteVariants` (variants, current) → optional lista. Imagem › "Variações de paleta…"
(`palette-variants`) e "Paleta ligada ao desenho" (`palette-linked`, marcável, segue o documento e o Desfazer) depois de
"Gerar rampa de cores…". Ver › "Variação de paleta" (`variant-menu`) depois de "Slices": "Original" + uma ação por
variação, exclusivas; refeito quando as variações mudam; escolher manda o índice para canvas e Prévia e diz no status
"Vendo a variação \"<nome>\". A pintura usa as cores reais.". PalettePanel: o duplo clique usa `editPaletteColor`.
Exportar: com `variant == kExportEachVariant`, repete a exportação (inclusive "Cada tag") para cada caminho de
`variantExportPaths`, com `paletteVariant` −1, 0, 1…; o status conta os arquivos.

- [ ] Testes: tst_mainwindow `variantsMenuFollowsDocument` (criar duas variações pelo gancho → submenu com Original + 2;
  escolher a 2ª → canvas e Prévia com índice 1; desfazer → submenu só Original e canvas −1),
  `paletteLinkedToggleIsUndoable`, `exportEachVariantWritesFiles` (spritesheet: `x.png`, `x_a.png`, `x_b.png` com a cor
  trocada; com "Cada tag", `x_a_andar.png`); tst_palettepanel `doubleClickRecolorsWhenLinked`;
  `menusHaveExactTexts` com os itens novos.
- [ ] Implementar; README "### Variações de paleta". Commit "Window: palette variants".

## Fechamento
- `ctest --preset dev` verde; capturas do diálogo e de uma variação no canvas; revisão final (self-review); merge
  `--no-ff` no `main`.
