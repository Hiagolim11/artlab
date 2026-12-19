# Girar em qualquer ângulo Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Imagem › Girar… gira a seleção ou a cel em qualquer ângulo inteiro com RotSprite ou pixel a pixel.

**Architecture:** `src/core/Rotate` faz Scale2x e a rotação de uma imagem; `RegionOps` aplica na seleção com o
padrão de `rotateSelection`; `RotateDialog` mostra a prévia; a janela liga tudo por um gancho de teste.

**Tech Stack:** C++20, Qt 6 Widgets, Qt Test.

**Spec:** docs/superpowers/specs/2026-12-19-girar-qualquer-angulo-design.md

## Global Constraints
- Ângulo inteiro −180…180, positivo = horário; texto de desfazer "Girar %1°".
- Métodos: "RotSprite (suave)" (padrão) e "Pixel a pixel".
- Múltiplos de 90° exatos; ±90° igual a `rotateSelection`.
- Nenhuma cor nova no resultado.

## Review Focus
- Seleção perto da borda: o que sai do sprite é cortado sem travar (Task 1).
- Seleção de formato livre: só os pixels dentro dela giram; os de fora ficam (Task 1).
- Camada travada/oculta/referência: nada acontece, sem passo de desfazer (Task 1).
- Área grande (512×512): a prévia não trava a janela (Task 2, prévia com atraso curto).
- Conteúdo solto (colado e não fixado): fixado antes de girar (Task 2, `finishInteraction`).

---

### Task 1: Núcleo — Scale2x, rotação e seleção

**Files:**
- Create: `src/core/Rotate.h`, `src/core/Rotate.cpp`; Modify: `src/core/CMakeLists.txt`, `src/core/RegionOps.h/.cpp`
- Test: `tests/tst_rotate.cpp` (novo, `artlab_add_test(rotate)`), `tests/tst_regionops.cpp`

**Interfaces:**
- Produces: `enum class RotateMethod { RotSprite, Nearest };`
  `QImage scale2x(const QImage& image);` (ARGB32, 2× o tamanho)
  `QImage rotatedImage(const QImage& image, int degrees, RotateMethod method, QPoint* offset = nullptr);`
  (`offset` = canto do resultado em relação ao canto de `image`)
  `bool rotateSelectionBy(Document& doc, int layer, int frame, int degrees, RotateMethod method);`

- [ ] Testes (tst_rotate): `scale2xCorner` (3×3 branco com vermelho acima e à esquerda do centro → pixel (2,2) da 2×
  vermelho, (3,3) branco); `scale2xSinglePixel` (1×1 → 2×2 da mesma cor); `rightAnglesExact` (0° = igual, offset 0;
  180° = `mirrored(true,true)`; 90° = `transformed(rotate(90))` com offset `((w-h)/2, (h-w)/2)`, nos dois métodos);
  `sizeAt45` (10×4 a 45° → 10×10, offset (0,−3)); `noNewColors` (duas cores a 30° → só elas e transparente, nos dois
  métodos); `methodsDiffer` (arte com degraus a 30°: RotSprite ≠ Pixel a pixel).
- [ ] Testes (tst_regionops): `rotateByNinetyMatchesRotate`; `rotateByAngleRotatesSelection` (45°: seleção muda,
  pixels fora dela intactos, desfazer volta cel e seleção, texto "Girar 45°"); `rotateByZeroOrLockedDoesNothing`;
  `rotateWholeCelClips` (8×8 opaco a 45° sem seleção: cantos transparentes, tamanho igual).
- [ ] Ver falhar (não compila), implementar, ver passar, suíte verde.
- [ ] Commit "Core: rotate by any angle (RotSprite)".

### Task 2: Diálogo e menu

**Files:**
- Create: `src/ui/RotateDialog.h/.cpp`; Modify: `src/ui/CMakeLists.txt`, `src/ui/MainWindow.h/.cpp`, `README.md`
- Test: `tests/tst_rotatedialog.cpp` (novo, `artlab_add_test(rotatedialog UI)`), `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: `rotatedImage`, `RotateMethod`, `rotateSelectionBy`, `copySelection`.
- Produces: `struct RotateOptions { int degrees = 15; RotateMethod method = RotateMethod::RotSprite; };`
  `RotateDialog(const QImage& content, const RotateOptions& initial, QWidget*)`, `options()`, `previewImage()`;
  objectNames `rotateAngle` (QSpinBox), `rotateSlider`, `rotateMethod`, `rotatePreview`.
  Gancho `MainWindow::askRotate(const QImage& content)` → `std::optional<RotateOptions>`; ação "Girar…"
  (`rotate-any`) logo depois de "Girar 90° anti-horário".

- [ ] Testes: tst_rotatedialog `defaultsAndRanges` (título "Girar", 15°, −180…180, sufixo "°", métodos na ordem,
  OK "Girar"); `sliderFollowsSpin`; `previewMatchesCore` (`previewImage() == rotatedImage(content, 30, Nearest)` após
  mudar); tst_mainwindow `rotateAnyAngleAction` (posição no menu, gancho recebe `copySelection`, 45° muda a cel com
  desfazer "Girar 45°", cancelar não faz nada).
- [ ] Implementar (prévia por QTimer de 60 ms, zoom inteiro sobre xadrez), README "### Girar em qualquer ângulo".
- [ ] Commit "Window: rotate dialog".

## Fechamento
- `ctest --preset dev` verde; revisão final (self-review); merge `--no-ff` no `main`.
