# Quadros ligados Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Cels ligadas: quadros de uma camada que compartilham a mesma imagem.

**Architecture:** `Sprite` guarda cada cel como `std::shared_ptr<QImage>`; `LayerData::links` leva as ligações nos
retratos; `FrameOps` ganha ligar/desligar/duplicar ligado; `.pxa` e mesclar respeitam; a janela e a timeline mostram.

**Tech Stack:** C++20, Qt 6 Widgets, Qt Test.

**Spec:** docs/superpowers/specs/2026-12-19-quadros-ligados-design.md

## Global Constraints
- Textos de desfazer: "Ligar cels", "Desligar cels", "Duplicar quadro ligado".
- `.pxa`: chave "links" na camada só quando há ligação; um PNG por cel como antes.
- Camada travada, oculta ou de referência: ligar/desligar devolve false.

## Review Focus
- Copiar um Sprite não pode fazer as duas cópias dividirem imagens (Task 1).
- Apagar quadros até sobrar um de um grupo: ele vira cel comum (Task 1).
- Arquivo com "links" inválido (tamanho errado, número negativo): abre sem ligações, não falha (Task 2).
- Desfazer uma pintura numa cel ligada volta todos os quadros (Task 1).
- Timeline com muitos quadros: desenhar o traço sem varrer tudo por cel (Task 3, `sameCel` vizinho).

---

### Task 1: Modelo e operações de quadro

**Files:**
- Modify: `src/core/Sprite.h/.cpp`, `src/core/FrameOps.h/.cpp`, `src/core/Document.cpp`
- Test: `tests/tst_sprite.cpp`, `tests/tst_frameops.cpp`

**Interfaces:**
- Produces: `LayerData::links` (`std::vector<int>`, 0 = própria; vazio = nenhuma ligação);
  `QList<int> Sprite::linkedFrames(int layer, int frame) const` (inclui o próprio; ordenado);
  `bool Sprite::sameCel(int layer, int a, int b) const`; cópia de `Sprite` profunda;
  `int addLinkedFrame(Document&, int after)`; `bool linkCels(Document&, int layer, const QList<int>& frames)`;
  `bool unlinkCels(Document&, int layer, const QList<int>& frames)`; `Document::notifyPixelsChanged` avisa também os
  quadros ligados.

- [ ] Testes tst_sprite: `linkedCelsShareImage` (restore com links {0,1,1} → pintar no 1 aparece no 2; `linkedFrames`,
  `sameCel`; snapshot devolve os links); `copyIsDeep` (cópia não divide imagens nem perde ligações);
  `invalidLinksAreIgnored` (links de tamanho errado → sem ligação).
- [ ] Testes tst_frameops: `linkCelsUsesFirstImage` (+ desfazer); `unlinkCelsCopies`; `linkOnLockedLayerRefused`;
  `addLinkedFrameLinksEveryLayer`; `deleteAndMoveKeepLinks`; `paintUndoOnLinkedCel` (PaintCommand desfeito volta os
  dois); `notifyReachesLinkedFrames` (sinal pixelsChanged para os dois quadros).
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "Core: linked cels".

### Task 2: Arquivo, mesclar e redimensionar

**Files:**
- Modify: `src/core/PxaFormat.cpp`, `src/core/LayerOps.cpp`
- Test: `tests/tst_pxa.cpp`, `tests/tst_layerops.cpp`, `tests/tst_canvasops.cpp`

- [ ] Testes: tst_pxa `linksRoundTrip` (salvar/abrir mantém; JSON só tem "links" na camada ligada),
  `badLinksOpenUnlinked`; tst_layerops `mergeDownKeepsMatchingLinks`; tst_canvasops `resizeKeepsLinks`.
- [ ] Ver falhar, implementar, ver passar, suíte verde. Commit "Core: save and merge linked cels".

### Task 3: Menu e timeline

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`, `src/ui/TimelinePanel.cpp`, `README.md`
- Test: `tests/tst_mainwindow.cpp`, `tests/tst_timelinepanel.cpp`

- [ ] Testes: tst_mainwindow `linkedFrameActions` (menu Quadro com "Duplicar quadro ligado" depois de "Duplicar
  quadro", "Ligar cels" e "Desligar cels"; ligar com um quadro só → status "Selecione dois ou mais quadros na
  timeline."; desligar sem ligação → "Essas cels não estão ligadas."); tst_timelinepanel `linkedCelsDrawConnector`
  (pixel no meio entre os pontos de duas cels ligadas tem a cor do texto; sem ligação, não).
- [ ] Implementar; README "### Quadros ligados". Commit "Window: linked cels".

## Fechamento
- `ctest --preset dev` verde; revisão final (self-review); merge `--no-ff` no `main`.
