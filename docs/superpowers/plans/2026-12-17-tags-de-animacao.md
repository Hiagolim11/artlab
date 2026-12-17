# Tags de animação — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Tags de animação (nome, quadros, cor, sentido) no modelo, no `.pxa`, no JSON exportado (`meta.frameTags` do Aseprite), na prévia e numa faixa da timeline, com Desfazer.

**Architecture:** `FrameTag` mora no `SpriteStructure`, então o `StructureCommand` das operações de quadro já desfaz tags. Funções puras em `Tags.h` (sequência de reprodução, ajuste ao inserir/apagar quadro, sobreposição). Operações de tag em `FrameOps`. A prévia toca uma lista de quadros (a sequência da tag) por cima do `AnimationPlayer` existente. A timeline ganha uma faixa de tags acima dos números.

**Tech Stack:** C++20, Qt 6.8 Widgets, Qt Test, CMake/Ninja.

**Spec:** `docs/superpowers/specs/2026-12-17-tags-de-animacao-design.md`

## Global Constraints

- Textos pt-BR; objectNames em inglês. Sentidos na interface: "Para frente", "Ao contrário", "Vai e volta"; no arquivo e no JSON: `forward`, `reverse`, `pingpong`.
- Tags nunca se sobrepõem e ficam ordenadas por `from`.
- Passos de Desfazer: "Nova tag", "Editar tag", "Apagar tag".
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Apagar o último quadro de uma tag de um quadro só: a tag some, e Desfazer a traz de volta.
- `.pxa` com tag fora do intervalo ou sobreposta (arquivo editado à mão): abre, ignorando só a tag ruim.
- Exportar um intervalo que corta uma tag ao meio: `from`/`to` renumerados dentro do intervalo.
- Prévia tocando uma tag que é apagada: volta a "Tudo" sem índice inválido.
- Timeline com tags e o arrastar de quadros pelo cabeçalho: o clique na faixa de tags não arrasta quadro.

---

### Task 1: Modelo — FrameTag, Sprite, operações de quadro e de tag

**Files:**
- Create: `src/core/Tags.h`, `src/core/Tags.cpp`; `tests/tst_tags.cpp`
- Modify: `src/core/Sprite.h/.cpp`, `src/core/FrameOps.h/.cpp`, `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_frameops.cpp`

**Interfaces:**
- Produces (Tags.h):
  - `enum class TagDirection { Forward, Reverse, PingPong };`
  - `struct FrameTag { QString name; int from = 0; int to = 0; QRgb color = qRgb(0xC0,0x3A,0x3A); TagDirection direction = TagDirection::Forward; bool operator==(const FrameTag&) const = default; };`
  - `QString tagDirectionKey(TagDirection d);` / `std::optional<TagDirection> tagDirectionFromKey(const QString& key);`
  - `QList<int> tagSequence(const FrameTag& tag);` (uma volta)
  - `void shiftTagsForInsert(std::vector<FrameTag>& tags, int index);` / `void shiftTagsForErase(std::vector<FrameTag>& tags, int index);`
  - `int overlappingTag(const std::vector<FrameTag>& tags, int from, int to, int ignore = -1);` (−1 = nenhuma)
  - `QRgb defaultTagColor(int n);` (8 cores em ciclo)
- Produces (Sprite): `std::vector<FrameTag>& tags();` + const; `SpriteStructure::tags`.
- Produces (FrameOps): `int addTag(Document& doc, FrameTag tag, QString* error = nullptr);` (índice depois de ordenar, ou −1), `bool setTag(Document& doc, int index, FrameTag tag, QString* error = nullptr);`, `bool removeTag(Document& doc, int index);`

- [ ] **Step 1: Testes que falham.** `tst_tags.cpp`:
  - `sequenceByDirection`: tag 2–4: Forward `{2,3,4}`, Reverse `{4,3,2}`, PingPong `{2,3,4,3}`; tag 5–5 PingPong `{5}`; tag 1–2 PingPong `{1,2}`.
  - `directionKeys`: ida e volta das três chaves; `tagDirectionFromKey("x")` vazio.
  - `insertShifts`: tags [1–2] e [4–5]; `shiftTagsForInsert(t, 3)` → [1–3], [5–6]; `shiftTagsForInsert(t, 1)` em [1–2] → [2–3]; inserir em 3 numa tag [1–2] (logo depois do fim) → [1–3].
  - `eraseShrinksAndDrops`: [1–2],[4–4]; erase 4 → só [1–2]; erase 0 → [0–1]; erase 1 em [1–2] → [1–1].
  - `overlap`: tags [1–2],[5–6]: `overlappingTag(t,2,3)==0`, `(3,4)==-1`, `(6,9)==1`, `(1,2,0)==-1`.
  - `defaultColorsCycle`: `defaultTagColor(0)!=defaultTagColor(1)`, `defaultTagColor(8)==defaultTagColor(0)`.
  `tst_frameops.cpp` (novos):
  - `addTagSortsAndUndoes`: 6 quadros; `addTag(doc,{"b",3,4})==0`; `addTag(doc,{"a",0,1})==0` e a "b" vai para o índice 1; texto "Nova tag"; undo → só "b".
  - `addTagRejectsBadRanges`: from>to, to>=frameCount, from<0 → −1 com erro; sobreposta → −1 e erro "Esses quadros já têm a tag \"b\"."; nome vazio vira "Tag 2" (com uma tag já existente).
  - `setAndRemoveTag`: `setTag` muda nome/cor/sentido ("Editar tag"); igual → false sem passo; mover para sobrepor outra → false; `removeTag` ("Apagar tag"); índice inválido → false.
  - `frameOpsAdjustTags`: tag [1–2]; `addFrame(doc,2,false)` → [1–3]; `deleteFrame(doc,0)` → [0–2]; undo do delete → [1–3]; tag [5–5] em quadro único apagado → some; undo traz.
  - `moveFrameKeepsTags`: tag [1–2]; `moveFrame(doc,0,3)` → tag continua [1–2].

- [ ] **Step 2: Ver falhar** — build de `tst_tags` falha (Tags.h não existe).

- [ ] **Step 3: Implementar.** `Sprite::structureSnapshot` inclui `tags_`; `restoreStructure` restaura. `addFrame`/`deleteFrame` chamam os ajustes no retrato `next`. `addTag`/`setTag` validam faixa e sobreposição, nome vazio → `tr("Tag %1").arg(tags.size()+1)` (no add) e ordenam por `from` (`std::stable_sort`). Erros: "Escolha quadros que existem." e "Esses quadros já têm a tag \"%1\".". Cores padrão (ordem): `#C03A3A #D9822B #D4C23A #4FA34F #3A8FC0 #7B4FC0 #C04F9A #8A8A8A`.

- [ ] **Step 4: Ver passar** + suíte.

- [ ] **Step 5: Commit** — "Core: animation tags in the sprite structure, undoable".

### Task 2: Arquivos — `.pxa` e `meta.frameTags` no JSON

**Files:** Modify `src/core/PxaFormat.cpp`, `src/core/Export.cpp`; Test `tests/tst_pxa.cpp`, `tests/tst_export.cpp`

**Interfaces:** Consumes `FrameTag`, `tagDirectionKey/FromKey`, `overlappingTag` (Task 1).

- [ ] **Step 1: Testes que falham.**
  - tst_pxa `tagsRoundTrip`: 6 quadros, tags `{"idle",0,1,#4FA34F,Forward}`, `{"walk",2,5,#3A8FC0,PingPong}` → salvar e abrir → `tags()` igual.
  - tst_pxa `badTagsSkipped`: montar o project.json à mão (mesmo helper do teste de zip corrompido, se houver; senão salvar e reescrever o zip com miniz) com tags `{"a",0,1}`, `{"b",1,2}` (sobrepõe), `{"c",4,9}` (fora), `{"d",3,3,"direction":"x"}` → abre com `a` e `d` (sentido Forward).
  - tst_export `jsonHasFrameTags`: sprite com 4 quadros, tag `{"walk",1,3,qRgb(0x3A,0x8F,0xC0),Reverse}`; exportar tudo → `meta.frameTags[0]` == `{"name":"walk","from":1,"to":3,"direction":"reverse","color":"#3a8fc0ff"}`; sem tags → `frameTags` é array vazio.
  - tst_export `frameTagsFollowRange`: mesma tag, exportar quadros 2–3 (`firstFrame=2,lastFrame=3`) → `from 0, to 1`; exportar 0–0 → sem tags.

- [ ] **Step 2: Ver falhar.** — **Step 3: Implementar** ("tags" no project.json: `name`, `from`, `to`, `color` `#rrggbb`, `direction`; ao abrir, ignora a tag inválida ou sobreposta). — **Step 4: Ver passar** + suíte. — **Step 5: Commit** "Files: tags in .pxa and Aseprite frameTags in the sheet JSON".

### Task 3: Prévia toca a tag escolhida

**Files:** Modify `src/ui/PreviewPanel.h/.cpp`; Test `tests/tst_previewpanel.cpp`

**Interfaces:**
- Consumes `tagSequence` (Task 1).
- Produces: `QComboBox` objectName `previewTagCombo` (itens "Tudo" e os nomes); `void PreviewPanel::setTag(int index);` (−1 = Tudo); `int tag() const;`; `QList<int> sequence() const;`; `shownFrame()` passa a devolver `sequence()[player().frame()]`.

- [ ] **Step 1: Testes que falham.**
  - `comboListsTags`: doc com tags "idle","walk" → combo com "Tudo","idle","walk"; `addTag` de outra → combo atualiza.
  - `playsOnlyChosenTag`: 6 quadros de 100 ms, tag `{"walk",2,4,Reverse}`; `setTag(0)`; relógio falso do player em 0, 100, 200, 300 ms → `shownFrame()` 4, 3, 2, 4.
  - `pingPongSequence`: tag 1–3 PingPong → `sequence()=={1,2,3,2}`.
  - `removedTagFallsBackToAll`: `setTag(0)`, `removeTag(doc,0)` → `tag()==-1`, combo em "Tudo", `sequence().size()==frameCount`.

- [ ] **Step 2–5:** ver falhar, implementar (o player recebe as durações da sequência), ver passar + suíte, commit "Preview: play one animation tag".

### Task 4: Faixa de tags na timeline

**Files:** Modify `src/ui/TimelinePanel.h/.cpp`; Test `tests/tst_timelinepanel.cpp`

**Interfaces:**
- Produces: `QRect TimelinePanel::tagRect(int index) const;` (coordenadas de `timelineGrid`; vazio se não existe); sinal `void tagClicked(int index);`; a faixa tem altura `tagBar_` (16; `kTouchTarget / 2` no modo toque) e fica acima do cabeçalho — `headerRect`/`cellRect` descem por ela.

- [ ] **Step 1: Testes que falham.**
  - `tagBarAboveHeader`: `headerRect(0).top() == tagBar` (> 0) e `tagRect(0)` cobre de `headerRect(from).left()` até `headerRect(to).right()`, com `bottom() < headerRect(0).top()`.
  - `clickingTagEmits`: `QSignalSpy` em `tagClicked`; clique no centro de `tagRect(1)` → spy com 1; o quadro atual não muda e nenhum `moveFrame` acontece (undo count igual).
  - `clickingEmptyTagBarDoesNothing`: clique na faixa fora das tags → nada.
  - `tagsRepaintOnChange`: `addTag` → `tagRect(0)` válido sem chamar nada.

- [ ] **Step 2–5:** ver falhar, implementar (pintura: barra da cor com o nome elidido em branco ou preto pelo brilho da cor), ver passar + suíte, commit "Timeline: tag bar above the frame numbers".

### Task 5: Diálogo de tag e janela

**Files:** Create `src/ui/TagDialog.h/.cpp`, `tests/tst_tagdialog.cpp`; Modify `src/ui/MainWindow.h/.cpp`, `src/ui/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes `FrameTag`, `addTag/setTag/removeTag`, `TimelinePanel::tagClicked`, `selectedFrames()`.
- Produces: `struct TagDialogResult { FrameTag tag; bool remove = false; };`; `TagDialog(const FrameTag& initial, bool editing, QWidget* parent = nullptr)`; `TagDialogResult result() const;`; objectNames `tagName`, `tagColor`, `tagDirection`, `removeTag`; MainWindow: gancho `std::function<std::optional<TagDialogResult>(const FrameTag& initial, bool editing)> askTag;`, ação "Nova tag…" (`new-tag`, no menu Quadro).

- [ ] **Step 1: Testes que falham.**
  - tst_tagdialog `newTagDefaults`: título "Nova tag"; `tagName` com o nome inicial; `tagDirection` com os 3 textos; sem `removeTag` visível.
  - tst_tagdialog `editShowsRemove`: título "Editar tag"; clicar `removeTag` → `result().remove` e o diálogo aceito.
  - tst_tagdialog `resultCarriesFields`: mudar nome e sentido ("Vai e volta") → `result().tag` com eles e a faixa inicial.
  - tst_mainwindow `newTagFromSelection`: 5 quadros; selecionar 1–3 na timeline (`setCurrentFrame(1)` + Shift+clique no cabeçalho 3); `askTag` devolve o inicial com nome "walk" → tag {walk,1,3}; o inicial recebido tem `from 1, to 3` e cor `defaultTagColor(0)`.
  - tst_mainwindow `tagClickEditsAndRemoves`: com uma tag; `askTag` devolve nome "run" → editada; depois `remove=true` → apagada; erro de sobreposição vai para `showError`.

- [ ] **Step 2–5:** ver falhar, implementar (cor pelo `pickColor` de `TouchColorDialog.h`, como o Novo sprite), ver passar + suíte, commit "Window: New tag and editing tags from the timeline".

## Fechamento

- `ctest --preset dev` 100% verde; captura da timeline e da prévia com tags.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
