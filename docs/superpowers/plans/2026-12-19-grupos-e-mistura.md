# Grupos e modos de mistura Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Modo de mistura por camada e grupos de camadas de um nível.

**Architecture:** `LayerInfo` ganha `blend`, `group` e `groupId`; `Composite` mistura cada camada pelo modo dela e junta
cada grupo numa imagem à parte; `LayerOps` ganha `setLayerBlend`, `addGroup`, `moveLayerTo`/`moveLayerStep` com as
regras de borda; `Sprite::restoreLayers` normaliza grupos; o painel Camadas e a timeline mostram.

**Tech Stack:** C++20, Qt 6 Widgets, Qt Test.

**Spec:** docs/superpowers/specs/2026-12-19-grupos-e-mistura-design.md

## Global Constraints
- Textos de desfazer: "Modo de mistura", "Novo grupo"; mover continua "Mover camada".
- `.pxa`: "blend" só quando não é Normal; "group"/"groupId" só em grupos; tudo inválido vira camada solta/Normal.
- A linha do grupo nunca tem pixels e `isEditable` é false nela e nas camadas de grupo oculto/travado.

## Review Focus
- Camada com `groupId` órfão (sem grupo acima, ou separada do grupo) vira solta, nunca quebra (Task 2).
- Grupo oculto esconde as camadas dele na composição, mas exportar com ocultas inclui (Task 2).
- Subir um grupo que tem outro grupo acima pula o grupo inteiro (Task 2).
- Mesclar abaixo entre grupo e camada, ou entre grupos diferentes, é recusado (Task 2).
- Camada de referência dentro de grupo oculto não aparece no editor (Task 2).

---

### Task 1: Modos de mistura no núcleo

**Files:**
- Modify: `src/core/Sprite.h` (enum `BlendMode`, `LayerInfo::blend`), `src/core/Composite.cpp`, `src/core/LayerOps.h/.cpp`, `src/core/PxaFormat.cpp`
- Create: `src/core/Blend.h/.cpp` (`QPainter::CompositionMode compositionMode(BlendMode)`, `QString blendKey(BlendMode)`, `BlendMode blendFromKey(const QString&)`, `QString blendName(BlendMode)`, `constexpr int kBlendModeCount = 13`)
- Test: `tests/tst_composite.cpp`, `tests/tst_layerops.cpp`, `tests/tst_pxa.cpp`

- [ ] Testes: tst_composite `multiplyDarkens` (base (200,100,50) + cima (128,128,128) Multiplicar → ~(100,50,25)), `screenLightens`, `blendOverTransparentIsNormal`; tst_layerops `setBlendIsUndoable` (texto "Modo de mistura"; mesmo modo → false), `mergeDownUsesBlend`; tst_pxa `blendRoundTrip` (JSON só tem "blend" na camada não Normal), `unknownBlendIsNormal`.
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "Core: layer blend modes".

### Task 2: Grupos no núcleo

**Files:**
- Modify: `src/core/Sprite.h/.cpp` (`LayerInfo::group`, `LayerInfo::groupId`; `bool isGroup(int)`, `int groupOf(int)` (índice do grupo ou -1), `int groupBottom(int header)`, `bool layerShown(int)`, normalização em `restoreLayers` e `normalizeGroups()`; `isEditable`), `src/core/Composite.cpp`, `src/core/LayerOps.h/.cpp`, `src/core/PxaFormat.cpp`, `src/ui/CanvasView.cpp`, `src/core/Reference.cpp`
- Test: `tests/tst_sprite.cpp`, `tests/tst_composite.cpp`, `tests/tst_layerops.cpp`, `tests/tst_pxa.cpp`

- [ ] Testes: tst_sprite `orphanGroupMembersBecomeLoose`, `groupHelpers`, `groupMakesMembersUneditable`; tst_composite `hiddenGroupHidesMembers`, `groupOpacityAppliesToWhole` (duas camadas opacas sobrepostas num grupo a 50% → 50% do de cima, não mistura das duas), `includeHiddenShowsHiddenGroup`; tst_layerops `addGroupWrapsLayer` (texto "Novo grupo", nome "Grupo 1", camada dentro), `addGroupRefusesNesting`, `stepIntoAndOutOfGroup`, `groupMovesWhole`, `groupJumpsOtherGroup`, `dragFollowsBorderRules`, `deleteGroupKeepsLayers`, `duplicateGroupCopiesMembers`, `newLayerOnGroupGoesInside`, `mergeAcrossGroupsRefused`; tst_pxa `groupsRoundTrip`, `groupCelsRefused` (cel numa linha de grupo → falha como referência).
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "Core: layer groups".

### Task 3: Painel e timeline

**Files:**
- Modify: `src/ui/LayersPanel.h/.cpp`, `src/ui/TimelinePanel.cpp`, `README.md`
- Test: `tests/tst_layerspanel.cpp`, `tests/tst_timelinepanel.cpp`

- [ ] Testes: tst_layerspanel `blendComboSetsMode` (objectName `blendCombo`, 13 itens, muda e segue a camada atual), `groupButtonWraps` (objectName `groupButton`, "Agrupar"; recusado em grupo), `groupRowCollapses` (clique na setinha esconde as linhas das camadas do grupo; de novo mostra), `upDownFollowRules` (Subir/Descer usam `moveLayerStep` e a camada atual segue o índice novo); tst_timelinepanel `groupRowHasNoDots`.
- [ ] Implementar; README "### Grupos e modos de mistura". Commit "Window: layer groups and blend modes".

## Fechamento
- `ctest --preset dev` verde; revisão final (self-review); merge `--no-ff` no `main`.
