# Camada de referência Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** camada que mostra uma imagem de referência no editor, fora da exportação e da prévia.

**Architecture:** a imagem mora em `LayerInfo` (cels da camada vazias, então composição/exportação/prévia não mudam);
o canvas desenha as referências antes ou depois do composto; o `.pxa` grava a imagem em `refs/`.

**Tech Stack:** C++20, Qt 6 Widgets, QtTest.

**Spec:** `docs/superpowers/specs/2026-12-19-camada-de-referencia-design.md`

## Global Constraints
- Textos em pt-BR. Lado máximo da referência: 4096 px. Opacidade inicial: 60%. Inserção no índice 0.
- Referência nunca é editável (`Sprite::isEditable` falso).

## Review Focus
- Inserir no índice 0 desloca os índices: a camada atual tem de continuar a mesma camada (teste na Task 2).
- `.pxa` com referência maior que 4096 px ou PNG corrompido não pode travar nem estourar memória (teste na Task 1).
- Duplicar camada de referência continua referência; desfazer a criação remove a camada (Task 1).
- Modo ladrilho não repete a referência nos vizinhos (Task 2, só desenho; conferir na captura).
- Exportar com a referência visível não muda o resultado (Task 2).

---

### Task 1: Referência no núcleo

**Files:** Create `src/core/Reference.h/.cpp`, `tests/tst_reference.cpp`; Modify `src/core/Sprite.h/.cpp`,
`src/core/LayerOps.h/.cpp`, `src/core/PxaFormat.cpp`, `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`,
`tests/tst_layerops.cpp`, `tests/tst_pxaformat.cpp`

**Interfaces:**
- Produces:
  - `LayerInfo::referenceImage` (`QImage`), `bool LayerInfo::isReference() const` (imagem não nula).
  - `constexpr int kMaxReferenceSide = 4096;` (Reference.h)
  - `QRectF referenceRect(QSize image, QSize sprite);` — cabe inteira, sem distorcer, centralizada (amplia ou reduz).
  - `std::optional<QRgb> referenceColorAt(const Sprite&, QPointF spritePoint);` — da referência visível mais de cima
    cujo pixel ali tem alfa > 0; a cor da imagem sem a opacidade da camada.
  - `bool referenceBehind(const Sprite&, int layer);` — abaixo de todas as camadas normais.
  - `QImage loadReferenceImage(const QString& path, QString* error);` — ARGB32, reduzida para caber em 4096.
  - `int addReferenceLayer(Document&, const QImage&, const QString& name);` (LayerOps) — índice 0, opacidade 60,
    -1 se imagem nula ou no limite de camadas.

- [ ] **Step 1: Testes que falham**
  - tst_reference `rectFitsSprite`: 200×100 em 64×64 → (0, 16, 64, 32); 16×16 em 64×32 → (16, 0, 32, 32).
  - `colorFromTopVisibleReference`: duas referências 2×2 (vermelha embaixo, azul em cima com um pixel transparente em
    (0,0)) num 4×4 → em (3,3) azul; em (0.5,0.5) vermelho; azul oculta → vermelho; fora do retângulo → nullopt.
  - `referenceBehindOnlyBelowNormal`: camadas [ref, normal, ref] → true, false(normal), false.
  - `loadScalesHugeImage`: PNG 5000×100 → 4096×82; arquivo que não é imagem → nula e erro não vazio.
  - tst_layerops `addReferenceLayerAtBottom`: índice 0, opacidade 60, nome, `isEditable(0, f)` falso em todo quadro,
    a camada que era 0 vira 1, desfazer remove; `duplicateLayer` da referência dá outra referência;
    `mergeLayerDown` recusa a referência e a camada logo acima dela.
  - tst_pxaformat `referenceRoundTrip`: salva e abre: mesma imagem, nome, opacidade, visível; cels vazias.
    `referenceTooLargeFails`: project.json apontando para PNG 4097×1 → abrir falha sem travar.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: reference layers".

### Task 2: Canvas, painel e menu

**Files:** Modify `src/ui/CanvasView.cpp`, `src/ui/LayersPanel.cpp`, `src/ui/MainWindow.h/.cpp`, `README.md`,
`tests/tst_canvasview.cpp`, `tests/tst_layerspanel.cpp`, `tests/tst_mainwindow.cpp`

**Interfaces:** Consumes everything from Task 1. Produces action "Imagem de referência…" (`reference-image`) em Arquivo › Importar.

- [ ] **Step 1: Testes que falham**
  - tst_canvasview `referenceIsDrawnAndPicked`: sprite 4×4 vazio + referência verde → o pixel da tela no centro do sprite
    é verde (opacidade 100%); conta-gotas em (1,1) emite verde; com cor pintada em (1,1), emite a cor pintada.
  - tst_layerspanel `referenceRowIsMarked`: linha da referência em itálico com a dica; "Mesclar abaixo" desligado com a
    camada logo acima da referência atual.
  - tst_mainwindow `importReferenceImage`: gancho devolve um PNG; 2 camadas, a 0 é referência, a camada atual continua a de
    desenho (índice 1); desfazer volta a 1 camada; exportar spritesheet sai transparente; status
    "Referência adicionada: <nome>"; `menusHaveExactTexts` com "Imagem de referência…" no fim de Importar.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; captura do canvas com referência; commit
  "Window: import reference image"; README: seção "Camada de referência".

## Fechamento
- `ctest --preset dev` verde.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
