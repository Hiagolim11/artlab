# Estúdio de Animação — Etapa 2 (Esqueleto) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Marcar o esqueleto do personagem no Estúdio de Animação: as 18 juntas do PixelLab, Esqueleto padrão,
Mover junta, partes automáticas com Pintar/Apagar parte, item, salvo no `.pxa` com desfazer, e Detectar (IA).

**Architecture:** O esqueleto é dado do projeto: mora no `Sprite` e no `SpriteStructure`, então desfazer, operações
de quadro e de tela e o `.pxa` o carregam como já carregam as slices. Regras puras (molde, partes, pincel, deslocar
e escalar, quadro base que acompanha o quadro, JSON) ficam em `core/Skeleton`. A interface ganha o `SkeletonEditor`
(sprite ampliado com juntas e partes, arrastar e pintar) e o painel "Esqueleto" no lugar de "Quadro base" no
`AnimationStudio`. Detectar (IA) é um pedido direto (sem tarefa em segundo plano) no `PixelLabClient`.

**Tech Stack:** C++20, Qt 6.8 (Widgets, Network), Qt Test, CMake presets `dev`.

**Spec:** `docs/superpowers/specs/2026-12-20-estudio-de-animacao-design.md` (seções "A área", "Esqueleto",
"IA do PixelLab", "Etapas" item 2, "Testes").

## Global Constraints

- Textos da interface em pt-BR. As juntas usam os rótulos do PixelLab (NOSE, NECK, RIGHT SHOULDER, RIGHT ELBOW,
  RIGHT ARM, LEFT SHOULDER, LEFT ELBOW, LEFT ARM, RIGHT HIP, RIGHT KNEE, RIGHT LEG, LEFT HIP, LEFT KNEE, LEFT LEG,
  RIGHT EYE, LEFT EYE, RIGHT EAR, LEFT EAR), nessa ordem, e aparecem em português.
- "Direito" é o do personagem: na vista de frente fica à esquerda de quem olha. Lado direito numa cor, esquerdo em outra.
- Editar o esqueleto nunca muda pixel nenhum; cada edição é um passo de desfazer do documento.
- O `.pxa` continua na versão 1: chave nova `skeleton` no `project.json` e `skeleton-parts.png` no zip (só se houver
  parte pintada à mão). Projeto sem esqueleto grava exatamente como antes. Esqueleto inválido no arquivo é ignorado
  e o projeto abre.
- Detectar (IA): `POST /v2/estimate-skeleton` com `{"image": {"type": "base64", "base64": …, "format": "png"}}`;
  resposta `{"keypoints": [{"x", "y", "label", "z_index"}], "usage": …}` com x/y em fração 0–1 da imagem enviada.
  Custa 0,1 geração: confirmação com custo e saldo antes, como os outros pedidos. Imagem até 256×256.
- A chave vai só em `Authorization: Bearer` para o endereço base; nenhum teste chama o PixelLab de verdade.
- Cada commit termina com as duas linhas de atribuição da sessão (Co-Authored-By e Claude-Session).
- Antes de cada tarefa: `export QT_ROOT=$HOME/Qt/6.8.3/gcc_64`; comandos a partir de `/home/user/artlab`.

## Review Focus

1. Mudar o Tamanho da tela ou Redimensionar o sprite depois de marcar o esqueleto: juntas e partes pintadas
   acompanham a arte (teste em Task 2).
2. Inserir, apagar ou mover quadros antes do quadro base: o quadro base acompanha o quadro dele, como as tags
   (teste em Task 2).
3. A detecção da IA chega depois que a pessoa abriu outro arquivo: não entra no documento novo (teste em Task 5).
4. Desfazer logo depois de mover uma junta, com o Estúdio aberto: o editor mostra o esqueleto de antes na hora
   (teste em Task 5).
5. Personagem de 1×1 ou muito fino, e quadro base vazio: o molde fica dentro do retângulo sem travar; com o quadro
   vazio, Esqueleto padrão e Detectar ficam desligados com o motivo (testes em Tasks 1 e 5).

---

### Task 1: Núcleo do esqueleto (juntas, molde, partes, JSON)

**Files:**
- Create: `src/core/Skeleton.h`, `src/core/Skeleton.cpp`
- Modify: `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`
- Test: `tests/tst_skeleton.cpp`

**Interfaces:**
- Produces (em `Skeleton.h`):
  ```cpp
  enum class SkeletonJoint { Nose, Neck, RightShoulder, RightElbow, RightArm, LeftShoulder, LeftElbow, LeftArm,
                             RightHip, RightKnee, RightLeg, LeftHip, LeftKnee, LeftLeg, RightEye, LeftEye, RightEar, LeftEar };
  constexpr int kSkeletonJoints = 18;
  enum class BodyPart : quint8 { None, Head, Torso, RightUpperArm, RightForearm, LeftUpperArm, LeftForearm,
                                 RightThigh, RightShin, LeftThigh, LeftShin, Item };
  constexpr int kBodyParts = 11; // sem None
  enum class SkeletonView { Side, Front };
  struct SpriteSkeleton {
      int baseFrame = 0;
      SkeletonView view = SkeletonView::Side;
      bool facingLeft = false;                       // só vale na vista de lado
      std::array<QPoint, kSkeletonJoints> joints{};  // pixel de cada junta, na ordem do enum
      QImage manualParts;                            // Grayscale8 do tamanho do sprite: 0 = automático, 1..11 = BodyPart; nula = nada pintado
      bool itemLeftHand = false;                     // mão que segura o item (false = direita)
      bool itemInFront = true;
      bool operator==(const SpriteSkeleton&) const = default;
  };
  QString skeletonLabel(SkeletonJoint j);
  std::optional<SkeletonJoint> skeletonJointFromLabel(const QString& label);
  QString skeletonJointName(SkeletonJoint j);
  QString bodyPartName(BodyPart p);
  bool isRightSide(SkeletonJoint j);
  bool isLeftSide(SkeletonJoint j);
  struct SkeletonBone { SkeletonJoint from, to; BodyPart part; };
  const std::vector<SkeletonBone>& skeletonBones();
  SpriteSkeleton defaultSkeleton(const QRect& bounds, SkeletonView view, bool facingLeft);
  QImage skeletonParts(const QImage& base, const SpriteSkeleton& s);
  void paintManualParts(SpriteSkeleton& s, QSize spriteSize, QPoint center, int brush, BodyPart part);
  SpriteSkeleton moveSkeleton(const SpriteSkeleton& s, QPoint offset, QSize newSize);
  SpriteSkeleton scaleSkeleton(const SpriteSkeleton& s, QSize from, QSize to);
  int skeletonBaseAfterInsert(int base, int index);
  int skeletonBaseAfterErase(int base, int erased, int newCount);
  int skeletonBaseAfterMove(int base, int from, int to);
  QJsonObject skeletonToJson(const SpriteSkeleton& s); // sem manualParts
  std::optional<SpriteSkeleton> skeletonFromJson(const QJsonObject& o, QSize spriteSize, int frameCount);
  ```

Regras:
- Nomes: nariz, pescoço, ombro dir., cotovelo dir., pulso dir., ombro esq., cotovelo esq., pulso esq., quadril dir.,
  joelho dir., tornozelo dir., quadril esq., joelho esq., tornozelo esq., olho dir., olho esq., orelha dir., orelha esq.
  Partes: cabeça, tronco, braço dir., antebraço dir., braço esq., antebraço esq., coxa dir., canela dir., coxa esq.,
  canela esq., item.
- Ossos, nesta ordem (desempate): cabeça = Neck–Nose, Nose–RightEye, Nose–LeftEye, RightEye–RightEar,
  LeftEye–LeftEar; tronco = RightShoulder–LeftShoulder, RightHip–LeftHip, Neck–RightHip, Neck–LeftHip,
  RightShoulder–RightHip, LeftShoulder–LeftHip; braço = Shoulder–Elbow; antebraço = Elbow–Arm; coxa = Hip–Knee;
  canela = Knee–Leg (direito antes do esquerdo). O item não tem osso.
- `defaultSkeleton`: junta = `bounds.left() + round(fx·(w−1))`, `bounds.top() + round(fy·(h−1))`. Lado olhando à
  esquerda usa `1 − fx`. Moldes (fx, fy):

  | junta | Frente | Lado (olhando à direita) |
  |---|---|---|
  | NOSE | .50 .12 | .64 .12 |
  | NECK | .50 .24 | .48 .24 |
  | RIGHT SHOULDER / ELBOW / ARM | .32 .27 / .24 .41 / .20 .54 | .46 .28 / .42 .42 / .50 .54 |
  | LEFT SHOULDER / ELBOW / ARM | .68 .27 / .76 .41 / .80 .54 | .52 .28 / .56 .42 / .62 .53 |
  | RIGHT HIP / KNEE / LEG | .40 .55 / .38 .76 / .37 .95 | .46 .55 / .50 .76 / .46 .95 |
  | LEFT HIP / KNEE / LEG | .60 .55 / .62 .76 / .63 .95 | .52 .55 / .56 .75 / .54 .95 |
  | RIGHT EYE / LEFT EYE | .44 .09 / .56 .09 | .58 .09 / .62 .09 |
  | RIGHT EAR / LEFT EAR | .36 .10 / .64 .10 | .44 .11 / .48 .11 |

- `skeletonParts`: Grayscale8 do tamanho de `base`; pixel com alfa 0 → 0; com parte pintada à mão (1..11) → ela;
  senão o osso mais perto do centro do pixel (distância ponto–segmento entre os centros das juntas). Nunca Item no
  automático.
- `paintManualParts`: quadrado de lado `brush` (preso em 1–8) com canto em `center − brush/2` (divisão inteira, como
  o pincel), cortado no sprite; cria `manualParts` na primeira pintura; `BodyPart::None` volta os pixels ao automático.
- `moveSkeleton`: soma `offset` às juntas e as prende no novo tamanho; `manualParts` é desenhada deslocada numa
  imagem nova do novo tamanho. `scaleSkeleton`: junta = `floor((p + 0.5) · novo / velho)` presa no novo tamanho;
  `manualParts` escalada por vizinho mais perto.
- Quadro base: inserir em `index ≤ base` → `base + 1`; apagar `erased < base` → `base − 1`; apagar o próprio quadro
  base → fica no mesmo índice preso em `newCount − 1`; mover segue o `moveFrame` (tira em `from`, insere em `to`):
  o quadro base que é o movido vai para `to`.
- JSON: `{"baseFrame", "view": "side"|"front", "facing": "right"|"left", "joints": [{"label","x","y"}…],
  "itemHand": "right"|"left", "itemInFront"}`. `skeletonFromJson`: falta alguma das 18 juntas ou rótulo
  desconhecido no lugar → nullopt; juntas presas no sprite; `baseFrame` preso em `[0, frameCount − 1]`.

- [ ] **Step 1: Testes** em `tests/tst_skeleton.cpp` (`artlab_add_test(skeleton)`):
  - `labelsMatchPixelLab`: `skeletonLabel(SkeletonJoint::Nose) == "NOSE"`, `RightArm == "RIGHT ARM"`,
    `LeftEar == "LEFT EAR"`; os 18 distintos; `skeletonJointFromLabel("RIGHT KNEE") == RightKnee`;
    `skeletonJointFromLabel("TAIL")` vazio.
  - `namesInPortuguese`: `skeletonJointName(RightArm) == "pulso dir."`, `Neck == "pescoço"`;
    `bodyPartName(BodyPart::RightForearm) == "antebraço dir."`, `Item == "item"`.
  - `sides`: `isRightSide(RightKnee)`, `isLeftSide(LeftEye)`, Nose e Neck em nenhum.
  - `defaultFrontInsideBounds`: `bounds = QRect(10, 4, 21, 41)`: todas dentro; `nose.y < neck.y < rightHip.y <
    rightKnee.y < rightLeg.y`; `RightShoulder.x < LeftShoulder.x`; simetria
    `RightShoulder.x − 10 == 30 − LeftShoulder.x`.
  - `defaultSideFacing`: olhando à direita `nose.x > neck.x`; à esquerda `nose.x < neck.x`, e cada junta à esquerda
    tem `x == 10 + 30 − x` da mesma junta à direita (mesmo `y`).
  - `defaultTinyBounds`: `QRect(5, 5, 1, 1)` → as 18 em (5, 5); `QRect(0, 0, 3, 2)` → todas dentro.
  - `partsNearestBone`: imagem 40×60 toda opaca, molde de frente em `QRect(0, 0, 40, 60)`: o pixel no meio de
    Elbow–Arm direito é RightForearm; no meio de Neck–Nose é Head; no meio de RightHip–RightKnee é RightThigh; o pixel
    no meio entre Neck e o meio dos quadris é Torso; o pixel 2 px abaixo do pulso direito (mão) é
    RightForearm; nenhum pixel é Item.
  - `manualPartsWin`: pintar Item em (20, 30) → `skeletonParts` dá Item ali; num pixel transparente pintado → 0.
  - `brushSquare`: `brush 3` em (10, 10) pinta x, y ∈ [9, 11] e não (12, 10); `brush 2` pinta [9, 10]; `brush 0` vira 1;
    `brush 9` vira 8; pintar em (0, 0) com `brush 4` não sai do sprite; `BodyPart::None` volta a 0.
  - `moveAndScale`: junta (3, 3) com `offset (5, −2)` e novo tamanho 40×40 → (8, 1); junta que sairia fica presa na
    borda; parte pintada em (1, 1) vai para (6, −1) e some; `scaleSkeleton` 32×32 → 64×64 leva (10, 10) a (21, 21) e a
    parte pintada em (10, 10) cobre (20..21, 20..21).
  - `baseFollowsFrames`: `skeletonBaseAfterInsert(3, 2) == 4`, `(3, 4) == 3`; `skeletonBaseAfterErase(3, 1, 5) == 2`,
    `(3, 3, 5) == 3`, `(3, 3, 3) == 2`, `(3, 5, 5) == 3`; `skeletonBaseAfterMove(3, 3, 0) == 0`, `(3, 0, 5) == 2`,
    `(3, 5, 0) == 4`, `(3, 1, 2) == 3`.
  - `jsonRoundTrip`: esqueleto com tudo fora do padrão volta igual (sem `manualParts`); `"joints"` com 17 itens →
    nullopt; junta (500, 500) num sprite 32×32 → (31, 31); `"baseFrame": 9` com 3 quadros → 2.
- [ ] **Step 2: Rodar** `ctest --preset dev -R skeleton` — Expected: FAIL (não compila: `Skeleton.h` não existe).
- [ ] **Step 3: Implementar** `Skeleton.h/.cpp` com as regras acima.
- [ ] **Step 4: Rodar** `ctest --preset dev -R skeleton` — Expected: PASS.
- [ ] **Step 5: Commit** "Estúdio: núcleo do esqueleto (juntas, molde e partes)".

### Task 2: Esqueleto no projeto (desfazer, quadros, tela e `.pxa`)

**Files:**
- Modify: `src/core/Sprite.h`, `src/core/Sprite.cpp`, `src/core/FrameOps.h`, `src/core/FrameOps.cpp`,
  `src/core/CanvasOps.cpp`, `src/core/PxaFormat.cpp`
- Test: `tests/tst_skeleton.cpp` (casos de documento), `tests/tst_pxa.cpp`

**Interfaces:**
- Consumes: Task 1.
- Produces: `SpriteStructure::skeleton` (`std::optional<SpriteSkeleton>`, último campo);
  `std::optional<SpriteSkeleton>& Sprite::skeleton()` e versão const;
  `bool setSkeleton(Document& doc, std::optional<SpriteSkeleton> skeleton, const QString& text);` em `FrameOps.h`
  (false e nada empilhado se igual ao atual; um passo de desfazer pelo `pushStructureEdit`).

Regras: `restoreStructure`/`restoreSized` normalizam o esqueleto (quadro base preso; `manualParts` de tamanho
diferente do sprite vira nula; juntas presas). `addFrame`, `addLinkedFrame`, `deleteFrame` e `moveFrame` ajustam o
quadro base com as funções da Task 1. `resizeCanvas` usa `moveSkeleton(offset)`, `scaleSprite` usa `scaleSkeleton`
(no `transform`, ao lado das slices). `.pxa`: grava `skeleton` (e `skeleton-parts.png` Grayscale8 se `manualParts`
não for nula); ao abrir, `skeletonFromJson` + o PNG (tamanho errado → sem partes pintadas).

- [ ] **Step 1: Testes**:
  - em `tst_skeleton.cpp`: `setSkeletonUndo` (`setSkeleton(doc, s, "Esqueleto padrão")` → igual a `s`,
    `undoText() == "Esqueleto padrão"`; desfazer → sem esqueleto; refazer → `s`; o mesmo `s` de novo → false e
    `undoStack().count()` igual; os pixels das cels não mudam);
    `frameOpsMoveBase` (base 1 em 3 quadros: `addFrame(doc, 0, false)` → base 2; `deleteFrame(doc, 0)` → 1;
    `moveFrame(doc, 1, 2)` → 2; desfazer tudo → 1);
    `canvasOpsMoveSkeleton` (sprite 32×32, junta (10, 10), parte pintada em (10, 10): `resizeCanvas` para 40×40 âncora
    no meio → junta (14, 14) e parte em (14, 14); desfazer → (10, 10); `scaleSprite` para 64×64 → (21, 21)).
  - em `tst_pxa.cpp`: `skeletonRoundTrip` (com partes pintadas, ida e volta igual); `noSkeletonUnchanged` (sem
    esqueleto: `project.json` sem a chave `skeleton` e zip sem `skeleton-parts.png`); `badSkeletonIgnored`
    (`skeleton` com 17 juntas → abre, sem esqueleto); `partsWrongSizeDropped` (PNG 8×8 num sprite 32×32 → esqueleto
    sem `manualParts`); `version` continua 1.
- [ ] **Step 2: Rodar** `ctest --preset dev -R "skeleton|pxa"` — Expected: FAIL (`setSkeleton`/`skeleton()` não existem).
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar a suíte inteira** `ctest --preset dev` — Expected: todos passam.
- [ ] **Step 5: Commit** "Estúdio: esqueleto no projeto (desfazer, quadros, tela e .pxa)".

### Task 3: Detectar esqueleto com o PixelLab

**Files:**
- Modify: `src/core/PixelLab.h`, `src/core/PixelLab.cpp`, `src/ui/PixelLabClient.h`, `src/ui/PixelLabClient.cpp`
- Test: `tests/tst_pixellab.cpp`, `tests/tst_pixellabclient.cpp`

**Interfaces:**
- Consumes: `skeletonJointFromLabel`, `kSkeletonJoints` (Task 1).
- Produces:
  ```cpp
  constexpr double kSkeletonEstimateCost = 0.1;
  QByteArray estimateSkeletonBody(const QImage& image);
  struct SkeletonEstimate { std::array<std::optional<QPoint>, kSkeletonJoints> joints; std::optional<double> charged; };
  std::optional<SkeletonEstimate> parseSkeletonEstimate(const QByteArray& json, QSize imageSize, QString* error);
  // PixelLabClient
  bool estimateSkeleton(const QImage& image); // false sem chave ou com outra detecção em andamento
  void cancelSkeleton();                      // larga a resposta (não emite nada)
  bool isEstimating() const;
  signals: void skeletonReady(const SkeletonEstimate& estimate); void skeletonFailed(const QString& message);
  ```

Regras: pixel = `clamp(floor(x · largura), 0, largura − 1)` (idem y). Rótulo desconhecido é ignorado; junta que não
veio fica vazia. Nenhuma junta conhecida, ou JSON inválido → erro "O PixelLab não achou o esqueleto nesse quadro.".
`usage.generations` vira `charged`. Erros HTTP por `pixelLabHttpError`. Independente da animação (pode rodar junto).

- [ ] **Step 1: Testes**:
  - `tst_pixellab.cpp`: `estimateSkeletonBodyHasImage` (objeto com só `image`, `type` "base64", `format` "png", PNG
    que decodifica no mesmo tamanho); `parseSkeletonEstimateToPixels` (imagem 40×60: NOSE x .5 y .25 → (20, 15);
    RIGHT ARM x 1.0 y 1.0 → (39, 59); "TAIL" ignorado; LEFT EAR ausente → vazia; `usage {"type":"generations",
    "generations":0.1}` → `charged == 0.1`); `parseSkeletonEstimateEmpty` (`{"keypoints":[]}` → nullopt e a mensagem).
  - `tst_pixellabclient.cpp`: `estimateSkeletonSendsImage` (POST `/v2/estimate-skeleton` com `Bearer pl-k` e corpo
    igual a `estimateSkeletonBody`; `skeletonReady` com as juntas); `estimateSkeletonError` (402 →
    `skeletonFailed(pixelLabHttpError(402, …))`); `estimateSkeletonNeedsKeyAndOneAtATime` (sem chave → false e nada
    enviado; segunda chamada com a primeira calada (`silent`) → false); `estimateSkeletonCancelled` (`cancelSkeleton`
    com a rota calada → nenhum sinal depois de 100 ms e `isEstimating()` false).
- [ ] **Step 2: Rodar** `ctest --preset dev -R pixellab` — Expected: FAIL (não compila).
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar** `ctest --preset dev -R pixellab` — Expected: PASS.
- [ ] **Step 5: Commit** "Estúdio: detectar esqueleto com o PixelLab".

### Task 4: Editor do esqueleto

**Files:**
- Create: `src/ui/SkeletonEditor.h`, `src/ui/SkeletonEditor.cpp`
- Modify: `src/ui/CMakeLists.txt`, `tests/CMakeLists.txt`
- Test: `tests/tst_skeletoneditor.cpp` (`artlab_add_test(skeletoneditor UI)`)

**Interfaces:**
- Consumes: Task 1 (`SpriteSkeleton`, `skeletonParts`, `paintManualParts`, `skeletonBones`, nomes, lados) e
  `linePoints` (`LineAlgorithms.h`).
- Produces:
  ```cpp
  class SkeletonEditor : public QWidget {
  public:
      enum class Mode { MoveJoint, PaintPart, ErasePart };
      void setBase(const QImage& base);                         // composição do quadro base
      void setSkeleton(const std::optional<SpriteSkeleton>& s);
      const std::optional<SpriteSkeleton>& skeleton() const;
      void setMode(Mode m); void setPaintPart(BodyPart p); void setBrushSize(int px); void setShowParts(bool on);
      QPoint widgetPoint(QPoint pixel) const;                   // centro do pixel na tela do widget
  signals:
      void edited(const SpriteSkeleton& after, const QString& undoText);
      void jointHovered(const QString& name);                   // "" fora das juntas
  };
  ```

Regras: xadrez de fundo e o quadro base na maior escala inteira que cabe (mínimo 1), centrado. Por cima: partes
(com `setShowParts`) em cor translúcida por parte, ossos em linha e juntas em círculo; lado direito em tons quentes,
esquerdo em frios, nariz e pescoço claros. Mover junta: apertar a até `max(6 px, meia célula)` da junta mais perto
pega ela; arrastar a leva ao pixel sob o mouse, preso no sprite; soltar emite `edited(…, "Mover junta")` uma vez
(longe de junta, nada). Pintar/Apagar parte: aperta e arrasta pintando a linha (`linePoints`) entre as posições com o
pincel; soltar emite `edited(…, "Pintar parte")` ou `"Apagar parte"`. As partes são recalculadas ao soltar. Sem
esqueleto ou sem base: só mostra a base, não edita.

- [ ] **Step 1: Testes** (editor 320×320 visível, base 32×32 opaca, esqueleto com o molde de frente):
  - `dragsJointToPixel`: arrasta de `widgetPoint(pulso dir.)` até `widgetPoint({20, 15})` → um `edited` com
    `joints[RightArm] == (20, 15)` e texto "Mover junta"; `skeleton()` já mostra a junta nova.
  - `pressAwayDoesNothing`: clique num canto longe das juntas → nenhum `edited`.
  - `dragClampsInsideSprite`: soltar fora à direita → `x == 31`.
  - `paintsLineAndErases`: modo Pintar, Item, pincel 1: arrasta de (5, 5) a (9, 5) → um `edited` "Pintar parte" com
    os 5 pixels Item; modo Apagar no (7, 5) → `edited` "Apagar parte" e (7, 5) volta a 0.
  - `hoverNamesJoint`: mouse parado no pescoço → `jointHovered("pescoço")`; num canto vazio → `jointHovered("")`.
  - `noSkeletonNoEdits`: sem esqueleto, arrastar e pintar não emitem nada.
- [ ] **Step 2: Rodar** `ctest --preset dev -R skeletoneditor` — Expected: FAIL (não compila).
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar** `ctest --preset dev -R skeletoneditor` — Expected: PASS.
- [ ] **Step 5: Commit** "Estúdio: editor do esqueleto".

### Task 5: Painel Esqueleto no Estúdio, Detectar (IA) e README

**Files:**
- Modify: `src/ui/AnimationStudio.h`, `src/ui/AnimationStudio.cpp`, `README.md`
- Test: `tests/tst_animationstudio.cpp`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: Tasks 1–4.
- Produces: nada novo para fora; `AnimationStudio` passa a ler e gravar `doc->sprite().skeleton()` por `setSkeleton`.

Regras: o grupo "Quadro base" vira **Esqueleto**: `studio-base-frame` (Quadro base), `skeleton-view` (Lado, Frente),
`skeleton-facing` ("A arte olha para": Direita, Esquerda; desligado na Frente), `skeleton-editor`, botões
`skeleton-default` "Esqueleto padrão" e `skeleton-detect` "Detectar (IA)", ferramentas marcáveis exclusivas
`skeleton-move` "Mover junta" (padrão), `skeleton-paint` "Pintar parte", `skeleton-erase` "Apagar parte", a parte
`skeleton-part` (as 11 em português), `skeleton-brush` (Pincel 1–8), `skeleton-show-parts` "Mostrar partes" (ligado),
`skeleton-item-hand` ("Item na mão direita"/"Item na mão esquerda"), `skeleton-item-front` "Item na frente" e
`skeleton-hint` (nome da junta sob o mouse, ou o motivo/dica). Sem esqueleto: ferramentas e opções do item
desligadas, dica "Sem esqueleto: clique em Esqueleto padrão ou Detectar (IA)."; quadro base, vista e lado só valem no
Estúdio. Com esqueleto: o quadro base mostra o do esqueleto, e mudar quadro base, vista, lado, mão ou "na frente"
empilha "Editar esqueleto"; Esqueleto padrão troca só as juntas (guarda partes e opções), "Esqueleto padrão"; o
editor empilha os textos dele. Desfazer/refazer atualiza o painel e o editor. Esqueleto padrão e Detectar ficam
desligados com o quadro base vazio (dica "O quadro base está vazio: …", o mesmo texto da IA). Detectar: sem chave
→ desligado com "Cole sua chave do PixelLab em Preferências › IA."; personagem maior que 256 → desligado com o motivo
da IA; manda o recorte `aiCropRect` do quadro base; confirmação `Detectar o esqueleto com o PixelLab?\nCusto: ≈ 0,1
geração.` + ` Saldo: N gerações.` quando houver; durante o pedido o botão diz "Detectando…"; o resultado (juntas
somadas ao canto do recorte; as que faltarem ficam as atuais ou as do molde) entra como "Detectar esqueleto" com o
quadro base usado no pedido; erro → `showError`. `setDocument` larga a detecção (`cancelSkeleton`). A geração por
IA da etapa 1 continua usando o quadro base mostrado. README: parágrafo "Esqueleto" na seção do Estúdio.

- [ ] **Step 1: Testes**:
  - `tst_animationstudio.cpp`: `defaultSkeletonButton` (clicar → esqueleto no documento com quadro base 0, vista
    Lado, `undoText() == "Esqueleto padrão"`, ferramentas ligadas); `skeletonNeedsDrawnFrame` (quadro vazio →
    `skeleton-default` e `skeleton-detect` desligados e `skeleton-hint` contém "vazio"); `editorEditsUndo` (arrastar uma
    junta no editor → documento com a junta nova e "Mover junta"; `undo()` → `editor->skeleton()` igual ao de antes, na
    hora); `settingsAreEdits` (sem esqueleto, trocar a vista não empilha nada; com esqueleto, Frente → `view == Front`,
    "Editar esqueleto" e `skeleton-facing` desligado; quadro base 2 → `baseFrame == 1`); `detectAsksCostAndApplies`
    (servidor com `POST /v2/estimate-skeleton` respondendo as 18 juntas: o texto da confirmação contém
    "0,1 geração"; o documento fica com cada junta = canto do recorte + fração·tamanho do recorte; "Detectar
    esqueleto"); `detectRefusedSendsNothing` (confirmação false → nenhum pedido); `detectDisabledWithoutKey`;
    `detectIgnoredAfterNewDocument` (clicar em Detectar e trocar de documento na mesma volta → nenhum dos dois
    documentos ganha esqueleto e nenhum erro); a captura `saveSample` passa a mostrar o Esqueleto padrão.
  - `tst_mainwindow.cpp`: `skeletonSavedWithProject` (na janela, Esqueleto padrão, `saveTo` e `openFile` → o
    documento aberto tem o mesmo esqueleto e o painel mostra as ferramentas ligadas).
- [ ] **Step 2: Rodar** `ctest --preset dev -R "animationstudio|mainwindow"` — Expected: FAIL.
- [ ] **Step 3: Implementar e escrever o README.**
- [ ] **Step 4: Rodar a suíte inteira** `ctest --preset dev` — Expected: todos passam.
- [ ] **Step 5: Commit** "Estúdio: painel Esqueleto, Detectar (IA) e README".

## Fechamento

- `cmake --build --preset dev` sem avisos novos; `ctest --preset dev` todo verde (85 + 2 testes novos).
- Revisão do branch inteiro (autorrevisão, sem subagente) contra o spec e o Review Focus.
- Merge no main e push (procedimento da sessão).

## Decisões minhas (para o dono conferir)

- **Apagar parte** devolve os pixels à escolha automática (o osso mais perto); para tirar um pixel de uma parte,
  pinta-se a parte certa.
- O campo "Como ele é" (descrição em inglês do personagem) fica para a etapa 3, onde é usado.
- Com esqueleto, mudar quadro base, vista, lado ou o item entra no desfazer ("Editar esqueleto"); sem esqueleto não.
- Se o quadro base for apagado, o esqueleto fica e passa a usar o quadro que ficou naquela posição.
- Detectar manda o mesmo recorte da animação por IA; personagem maior que 256 px não detecta.
- As partes se recalculam quando a pessoa solta o mouse (não durante o arrasto), para não pesar em sprites grandes.
