# Exportar por tag — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** No diálogo Exportar, escolher Intervalo, uma tag, ou "Cada tag num arquivo".

**Architecture:** O núcleo (`Export.h`) ganha a ordem explícita de quadros, o nome de arquivo por tag e `exportTags()` que chama os exportadores atuais uma vez por tag. O diálogo ganha a lista `framesCombo` e `ExportRequest::tag`; a janela decide qual exportação chamar.

**Tech Stack:** C++20, Qt 6.8 Widgets, Qt Test, CMake/Ninja.

**Spec:** `docs/superpowers/specs/2026-12-17-exportar-por-tag-design.md`

## Global Constraints

- Textos pt-BR; objectNames em inglês. Itens da lista: "Intervalo", "Tag: <nome> (<de>–<até>)" (quadros contados a partir de 1), "Cada tag num arquivo".
- Status: "Exportado: N arquivos (<primeiro> … <último>)".
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Tag com nome que vira caminho (`../x`, `a/b`): nunca sai da pasta escolhida.
- Duas tags com o mesmo nome: não sobrescreve (a segunda ganha `_2`).
- Uma tag grande demais: nada é gravado, mensagem cita a tag.
- Tag apagada depois da última exportação: o diálogo volta para "Intervalo".
- GIF de tag "vai e volta" com 1 quadro: um quadro só, sem repetir.

---

### Task 1: Exportação por tag no núcleo

**Files:** Modify `src/core/Export.h/.cpp`, `tests/tst_export.cpp`

**Interfaces:**
- Produces:
  - `ExportOptions::frameOrder` (`QList<int>`, vazio = usa first/last); `exportFrameList` devolve essa lista (só quadros válidos; se nenhum valer, o intervalo).
  - `QString tagFileName(const QString& tagName);`
  - `QStringList tagExportPaths(const Sprite& sprite, const QString& basePath);` (uma por tag, na ordem das tags)
  - `ExportOptions tagExportOptions(const ExportOptions& base, const FrameTag& tag, ExportKind kind);` (intervalo da tag; no GIF, `frameOrder = tagSequence(tag)`)
  - `bool exportTags(const Sprite& sprite, ExportKind kind, const QString& basePath, const ExportOptions& options, const SheetOptions& sheet, QStringList* written, QString* error);`

- [ ] **Step 1: Testes que falham** (tst_export):
  - `tagFileNameKeepsLettersOnly`: "Correr rápido!" → "Correr_rápido"; "a/b:c" → "a_b_c"; "../x" → "x"; "  " → "tag".
  - `tagExportPathsAreUnique`: base "<dir>/heroi.gif", tags "andar", "andar", "pular" → heroi_andar.gif, heroi_andar_2.gif, heroi_pular.gif (todos na mesma pasta).
  - `gifTagFollowsDirection`: tag vai e volta 1–3 → GIF {1,2,3,2}; spritesheet {1,2,3}; tag ao contrário 0–2 no GIF → {2,1,0}; vai e volta de 1 quadro → {1}.
  - `exportTagsWritesOneSheetPerTag`: 4 quadros, tags A (0–1) e B (2–3) → heroi_A.png (2 células) + heroi_A.json com 2 frames e frameTags só "A"; idem B; `written` = os dois PNGs.
  - `exportTagsChecksAllBeforeWriting`: escala 10 numa tag grande que passa do limite → false, mensagem cita o nome da tag, nenhum arquivo na pasta.
  - `exportTagsNeedsTags`: sem tags → false, "O sprite não tem tags.".
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: export each tag to its own file".

### Task 2: Diálogo e janela

**Files:** Modify `src/ui/ExportDialog.h/.cpp`, `src/ui/MainWindow.cpp`, `tests/tst_exportdialog.cpp`, `tests/tst_mainwindow.cpp`, `README.md`

**Interfaces:**
- Consumes: `tagExportOptions`, `tagExportPaths`, `exportTags`.
- Produces: `ExportRequest::tag` (`int`, −1 = intervalo, ≥0 = só essa tag, `kExportEachTag` = −2); objectName `framesCombo`.

- [ ] **Step 1: Testes que falham.**
  - tst_exportdialog `framesComboListsTags`: sprite com tags "andar" (0–1) e "pular" (2–4) → itens "Intervalo", "Tag: andar (1–2)", "Tag: pular (3–5)", "Cada tag num arquivo"; escolher "pular" → de/até = 3/5 travados e `request().tag` = 1; "Cada tag" → `tag` = −2 e o texto do tamanho começa com "2 arquivos"; "Intervalo" destrava.
  - tst_exportdialog `framesComboWithoutTags`: só "Intervalo", desligado; `initial.tag` = 3 (não existe) → `request().tag` = −1.
  - tst_mainwindow `exportEachTagFromMenu`: 2 tags, gancho devolve spritesheet com `tag` −2 → os dois PNGs existem; status "Exportado: 2 arquivos (heroi_andar.png … heroi_pular.png)"; com `tag` 0 → só os quadros da tag no PNG pedido.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Window: export one tag or each tag"; README: parágrafo em "Exportar".

## Fechamento

- `ctest --preset dev` verde.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
