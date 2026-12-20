# Estúdio de Animação — Etapa 1 (a área + IA por texto) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Criar o modo **Animar** do ArtLab (Estúdio de Animação) com Prévia, Tomadas e Adicionar ao projeto, e a
geração por texto no PixelLab com a chave de cada usuário guardada no cofre do sistema e o texto traduzido do
português para o inglês sem internet.

**Architecture:** O que é dado e regra fica no núcleo (`artlab_core`, testável sem janela): pedidos e respostas
do PixelLab, tradutor com glossário embutido, recorte/recolocação/paleta e a operação "Adicionar ao projeto"
(um passo de desfazer). A interface (`artlab_ui`) ganha o cofre da chave (QtKeychain, vendorizado em
`third_party`), o cliente de rede assíncrono (tarefas em segundo plano com consulta periódica), a aba IA das
Preferências, o widget `AnimationStudio` e a troca Desenhar | Animar na `MainWindow`.

**Tech Stack:** C++20, Qt 6.8 (Widgets, Network, DBus no Linux), QtKeychain 0.18.0 (BSD-3), Qt Test, CMake
presets `dev`.

**Spec:** `docs/superpowers/specs/2026-12-20-estudio-de-animacao-design.md` (seções "A área", "IA do PixelLab",
"Etapas" item 1, "Testes").

## Global Constraints

- Textos da interface em pt-BR; nomes de tag sem acento, minúsculas.
- O Estúdio só **acrescenta** quadros; nunca altera quadros existentes.
- Nenhum gasto sem a pessoa ver o custo e clicar (confirmação antes de cada pedido de animação).
- A chave vai só em `Authorization: Bearer <chave>` para o endereço base do PixelLab (`https://api.pixellab.ai/v2/`);
  nunca no `.pxa`, na recuperação, em QSettings ou em log.
- Sem chave/sem internet, tudo o que o ArtLab já fazia continua igual; os botões de IA mostram
  "Cole sua chave do PixelLab em Preferências › IA".
- Nenhum teste chama o PixelLab de verdade (servidor falso local; endereço base configurável).
- Limites do PixelLab: imagem ≤ 256×256; v3: 4–16 quadros pares e largura×altura×quadros ≤ 524 288;
  PixMiniMax: 4–40 quadros, múltiplos de 4. Consulta da tarefa a cada 3 s; desiste depois de 10 min.
- Cada commit termina com as duas linhas de atribuição da sessão (Co-Authored-By e Claude-Session).
- Antes de cada tarefa: `export QT_ROOT=$HOME/Qt/6.8.3/gcc_64`; comandos a partir de `/home/user/artlab`.

## Review Focus

1. Personagem encostado na borda da tela, ou sprite maior que 256 com personagem pequeno: o recorte com margem e a
   recolocação devem devolver a animação exatamente no lugar do quadro base (teste em Task 4).
2. O PixelLab devolve quadros de tamanho diferente do enviado, ou o PixMiniMax devolve o quadro de entrada no
   índice 0: o resultado deve ser centrado no recorte e o quadro de entrada descartado (testes em Tasks 2 e 4).
3. Chave colada com espaço ou quebra de linha: deve ser limpa antes de guardar e enviar (teste em Task 1).
4. Uma consulta da tarefa falha por rede no meio da geração: tolerar até 3 falhas seguidas antes de desistir
   (teste em Task 5).
5. A geração termina depois que a pessoa abriu outro arquivo: o resultado não pode virar tomada do documento novo
   (teste em Task 7).

---

### Task 1: Cofre da chave (QtKeychain + ApiKeyStore)

**Files:**
- Create: `third_party/qtkeychain/` (do `qtkeychain_0.18.0.orig.tar.gz`, sha256
  `65b47f801b9e0e0df6cf5265c5b33ded3f3bb2ace671f61cf8e4ec62d8ee499c`, conferido no `.dsc` do Debian): a pasta
  `qtkeychain/` inteira e o `COPYING`; mais `third_party/qtkeychain/qkeychain_export.h` (shim estático).
- Modify: `third_party/CMakeLists.txt`, `CMakeLists.txt` (Qt6 DBus no Linux), `src/ui/CMakeLists.txt`,
  `src/ui/LicensesDialog.cpp`, `packaging/licenses/TERCEIROS.txt`, `.github/workflows/ci.yml`,
  `.github/workflows/package.yml`
- Create: `src/ui/ApiKeyStore.h`, `src/ui/ApiKeyStore.cpp`
- Test: `tests/tst_apikeystore.cpp`

**Interfaces:**
- Produces:
  ```cpp
  class ApiKeyStore : public QObject {
  public:
      struct Backend {                       // assíncrono; callbacks podem ser chamados na hora
          virtual ~Backend() = default;
          virtual void read(std::function<void(bool ok, const QString& key)> done) = 0; // ok=false: cofre indisponível
          virtual void write(const QString& key, std::function<void(bool ok)> done) = 0;
          virtual void remove(std::function<void(bool ok)> done) = 0;
      };
      static std::unique_ptr<Backend> systemBackend();  // QtKeychain, serviço "ArtLab", conta "pixellab-api-key"
      static std::unique_ptr<Backend> memoryBackend();  // cofre que funciona só na memória do processo (testes)
      explicit ApiKeyStore(std::unique_ptr<Backend> backend, QObject* parent = nullptr);
      void load();                    // lê; emite changed()
      void setKey(const QString& key);// tira espaços/quebras; vazio = forget(); sem cofre fica só na memória
      void forget();
      QString key() const; bool hasKey() const;
      bool persistent() const;        // false = cofre falhou, chave só até fechar
  signals: void changed();
  };
  ```
- Target CMake `qtkeychain` (STATIC) linkado PRIVATE em `artlab_ui`.

- [ ] **Step 1: Instalar `libsecret-1-dev` no ambiente (`sudo apt-get install -y libsecret-1-dev` ou sem sudo),
  vendorizar o QtKeychain e escrever o alvo `qtkeychain` em `third_party/CMakeLists.txt`**
  Fontes por plataforma (como o CMake original de `qtkeychain/CMakeLists.txt`): sempre `keychain.cpp`; Windows
  `keychain_win.cpp` + `plaintextstore.cpp`, define `USE_CREDENTIAL_STORE=1`, link `crypt32`; macOS
  `keychain_apple.mm`, link `-framework Foundation -framework Security`; Linux `keychain_unix.cpp gnomekeyring.cpp
  libsecret.cpp plaintextstore.cpp` + `qt6_add_dbus_interface` de `org.kde.KWallet.xml` (nome `kwallet_interface`),
  `HAVE_LIBSECRET=1` com `pkg_check_modules(LIBSECRET REQUIRED libsecret-1>=0.18.0)`, link `Qt6::DBus` e libsecret.
  Sem traduções, sem instalação; `AUTOMOC ON`; `qkeychain_export.h` define `QKEYCHAIN_EXPORT` vazio. CI e pacotes:
  acrescentar `libsecret-1-dev` ao `apt-get install` do Linux. Licença: `COPYING` copiado como
  `qtkeychain-LICENSE.txt` nos recursos de licença (como o miniz), linha `QtKeychain — BSD-3-Clause` no
  `LicensesDialog` e um parágrafo no `TERCEIROS.txt`.

- [ ] **Step 2: Escrever `tests/tst_apikeystore.cpp`** (registrar `artlab_add_test(apikeystore UI)`), com um
  `FakeBackend` do teste (ok configurável, guarda o que recebe):
  - `trimsPastedKey`: `setKey("  pl-abc\n")` → `key() == "pl-abc"` e o backend recebeu `"pl-abc"`.
  - `loadReadsBackend`: backend com `"pl-xyz"` → `load()` → `hasKey()`, `persistent()`, um `changed()`.
  - `unavailableKeepsInMemory`: backend com ok=false → `setKey("k")` → `key()=="k"`, `!persistent()`.
  - `forgetClearsBoth`: depois de `setKey`, `forget()` → `!hasKey()` e o backend recebeu `remove`.
  - `emptyKeyForgets`: `setKey("   ")` age como `forget()`.
  - `memoryBackendRoundTrip`: dois `ApiKeyStore` com `memoryBackend()` veem a mesma chave.

- [ ] **Step 3: Rodar** `cmake --preset dev && cmake --build --preset dev && ctest --preset dev -R apikeystore`
  Expected: FAIL (ApiKeyStore não existe) — depois do Step 4, PASS.

- [ ] **Step 4: Implementar `ApiKeyStore`** (systemBackend com `QKeychain::ReadPasswordJob` /
  `WritePasswordJob` / `DeletePasswordJob`, `setAutoDelete(true)`, erro `EntryNotFound` na leitura = ok com chave
  vazia; outros erros = ok=false). memoryBackend usa um `QString` estático do processo.

- [ ] **Step 5: Rodar a suíte inteira** `ctest --preset dev` — Expected: todos passam (80).

- [ ] **Step 6: Commit** "Estúdio: cofre da chave do PixelLab (QtKeychain)".

### Task 2: Núcleo do PixelLab (pedidos, respostas, limites, custo, erros)

**Files:**
- Create: `src/core/PixelLab.h`, `src/core/PixelLab.cpp`; Modify: `src/core/CMakeLists.txt`
- Test: `tests/tst_pixellab.cpp`

**Interfaces:**
- Produces:
  ```cpp
  enum class PixelLabModel { TextV3, PixMiniMax };
  struct PixelLabLimits { int minFrames, maxFrames, step, maxSide; qint64 pixelBudget; }; // budget 0 = sem limite
  PixelLabLimits pixelLabLimits(PixelLabModel m);       // v3 {4,16,2,256,524288}; PMM {4,40,4,256,0}
  QString checkAnimationRequest(PixelLabModel m, QSize size, int frames); // "" = ok; senão o motivo em pt-BR
  struct AnimationRequest { PixelLabModel model = PixelLabModel::TextV3; QImage firstFrame; QString action;
                            int frames = 8; bool enhance = false; };
  QString endpointPath(PixelLabModel m);                // "animate-with-text-v3" | "animate-pixminimax"
  QByteArray requestBody(const AnimationRequest& r);    // JSON compacto
  std::optional<double> estimatedGenerations(PixelLabModel m, QSize size, int frames);
  struct PixelLabJob { QString id; QString status; std::vector<QImage> images; std::optional<double> charged;
                       QString detail; };               // status: "processing" | "completed" | "failed"
  std::optional<PixelLabJob> parseJob(const QByteArray& json, PixelLabModel m, QString* error);
  struct PixelLabBalance { double remaining = 0, total = 0, usd = 0; QString plan, status; };
  std::optional<PixelLabBalance> parseBalance(const QByteArray& json, QString* error);
  QString pixelLabHttpError(int status, const QByteArray& body);
  ```

- [ ] **Step 1: Escrever `tests/tst_pixellab.cpp`** (`artlab_add_test(pixellab)`):
  - `limitsV3`: `checkAnimationRequest(TextV3, {64,64}, 8)` vazio; 7 quadros → mensagem com "pares";
    `{257,10}` → mensagem com "256"; `{256,256}, 10` → mensagem (orçamento 524 288).
  - `limitsPixMiniMax`: 40 ok; 42 → mensagem com "múltiplo de 4".
  - `bodyV3`: JSON com `first_frame.type == "base64"`, `first_frame.format == "png"`, `base64` decodifica para um
    PNG igual ao quadro, `action`, `frame_count`, `no_background == true`, `enhance_prompt`.
  - `bodyPixMiniMax`: campos `first_frame`, `description` (= action), `frame_count`, `no_background`,
    `enhance_prompt`; sem `action`.
  - `estimateCost`: PMM 64×64: 4→1, 8→1, 16→2, 24→4, 32→5, 40→6; PMM 200×200 → nullopt; v3 → nullopt.
  - `parseSubmit`: `{"background_job_id":"j1","status":"processing"}` → id "j1", status processing.
  - `parseCompletedV3`: `{"id":"j1","status":"completed","usage":{"type":"generations","generations":1},
    "last_response":{"images":[{"type":"base64","base64":"<png>","format":"png"}, …]}}` → todas as imagens,
    `charged == 1`. Aceitar também `base64` com prefixo `data:image/png;base64,`.
  - `parseCompletedPixMiniMaxDropsInput`: 3 imagens → 2 (índice 0 descartado).
  - `parseFailed`: `last_response.detail` texto → `detail`.
  - `parseBalance`: o exemplo da documentação `{"credits":{"type":"usd","usd":10.5},"subscription":{"type":
    "generations","status":"active","plan":"Tier 2: Pixel Artisan","generations":450,"total":2000}}` →
    remaining 450, total 2000, usd 10.5. (`subscription.generations` é o que **resta**.)
  - `httpErrors`: 401 → "A chave do PixelLab não foi aceita. Confira em Preferências › IA."; 402 → "Seu plano do
    PixelLab está sem gerações."; 429 → "O PixelLab já está fazendo outra tarefa sua. Espere ela terminar.";
    422 com `{"detail":"frame_count must be even"}` → "O PixelLab recusou o pedido: frame_count must be even";
    outro → "O PixelLab respondeu com erro (código N).".
- [ ] **Step 2: Rodar** `ctest --preset dev -R pixellab` — Expected: FAIL (não compila).
- [ ] **Step 3: Implementar.** Custo PMM (≤128 px de lado): ≤8 quadros = 1; ≤16 = 2; acima `2 + ceil((f−16)/6)`;
  lado > 128 → nullopt. Mensagens de limite: "O modelo v3 pede de 4 a 16 quadros, em número par.",
  "O PixMiniMax pede de 4 a 40 quadros, em múltiplo de 4.", "O personagem tem que caber em 256×256 px.",
  "Quadros demais para esse tamanho no modelo v3: diminua os quadros."
- [ ] **Step 4: Rodar** — Expected: PASS; suíte inteira verde.
- [ ] **Step 5: Commit** "Estúdio: pedidos e respostas do PixelLab".

### Task 3: Tradutor português → inglês

**Files:**
- Create: `src/core/PromptTranslate.h`, `src/core/PromptTranslate.cpp`, `resources/studio/glossario_pt_en.tsv`
- Modify: `src/core/CMakeLists.txt` (`qt_add_resources(artlab_core "artlab_core_resources" PREFIX "/" BASE
  "${CMAKE_SOURCE_DIR}/resources" FILES ".../studio/glossario_pt_en.tsv")`)
- Test: `tests/tst_prompttranslate.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct PromptTranslation { QString english; QStringList unknown; };
  PromptTranslation translatePrompt(const QString& portuguese); // glossário ":/studio/glossario_pt_en.tsv"
  ```

Formato do glossário (uma entrada por linha, `#` = comentário, campos separados por TAB):
`v <pt-infinitivo> <en-base> <en-ing> <en-s> [formas-extra]` · `n <pt> <en> [pt-plural en-plural]` ·
`adj <pt> <en> [pt-fem/plural...]` · `adv|prep|art|conj|pron <pt> <en>` · `frase <pt com espaços> <en>`.
Formas do verbo geradas pela regra: gerúndio (-ar→-ando, -er→-endo, -ir→-indo) → en-ing; 3ª pessoa (-ar→-a,
-er/-ir→-e) → en-s; 3ª plural (-am/-em) e infinitivo → en-base. `formas-extra` = lista `forma:ger|3s|base`
separada por vírgula, para irregulares (ex.: `cai:3s,caem:base,caindo:ger`; `está:3s,estão:base,estando:ger`).
Contrações como `prep`: no/na/nos/nas → "in the"; do/da/dos/das → "of the"; ao/à → "to the"; pelo/pela →
"through the"; num/numa → "in a". Artigos: o/a/os/as → "the"; um/uma → "a".

Regras: busca sem acento e sem maiúsculas; frase mais longa primeiro (até 6 palavras); `n` seguido de `adj` →
"adj n"; `n de n` (sem frase no glossário) → "n2 n1"; pontuação fica colada à palavra anterior; palavra
desconhecida que é inglês conhecido (aparece em alguma tradução do glossário) passa sem aviso; número passa;
outras desconhecidas passam como estão e entram em `unknown` (sem repetir).

Cobertura mínima do glossário: os verbos de movimento e ação (andar, caminhar, correr, pular, saltar, cair,
rolar, girar, esquivar, desviar, atacar, golpear, cortar, chutar, socar, bloquear, defender, agachar, levantar,
erguer, abaixar, lançar, atirar, disparar, conjurar, voar, flutuar, nadar, escalar, empurrar, puxar, segurar,
balançar, tremer, respirar, morrer, comemorar, dançar, acenar, apontar, virar, voltar, recuar, avançar, estar,
ser, ter, levar, sofrer, receber, carregar, beber, comer, dormir, sentar, deitar, olhar, gritar, rir, chorar),
partes do corpo, armas e objetos de RPG (espada, machado, arco, flecha, cajado, escudo, lança, adaga, martelo,
capa, elmo, armadura…), elementos e efeitos (fogo, gelo, raio, magia, fumaça, sangue, luz, sombra, veneno…),
direções e jeitos (frente, trás, cima, baixo, esquerda, direita, rápido, devagar, forte, leve, pesado…), as
frases ("de cima para baixo", "de baixo para cima", "bola de fogo", "levar dano", "para frente", "para trás",
"no ar", "em pé", "de joelhos", "golpe de espada"…), personagens (cavaleiro, guerreiro, mago, monstro…), e
números de 1 a 10 por extenso.

- [ ] **Step 1: Escrever os testes** (`artlab_add_test(prompttranslate)`), comparando `english` exato:
  "andando" → "walking"; "Correndo rápido" → "running fast"; "atacando com a espada" → "attacking with the sword";
  "pula e gira no ar" → "jumps and spins in the air"; "lançando uma bola de fogo" → "throwing a fireball";
  "espada grande" → "big sword"; "golpe de cima para baixo" → "strike from top to bottom";
  "o cavaleiro levanta o escudo" → "the knight raises the shield"; "está pulando" → "is jumping";
  "pula, gira e cai." → "jumps, spins and falls."; "walking forward" → "walking forward" com `unknown` vazio;
  "dançando xablau" → "dancing xablau" com `unknown == {"xablau"}`; "" → "".
- [ ] **Step 2: Rodar** `ctest --preset dev -R prompttranslate` — Expected: FAIL.
- [ ] **Step 3: Escrever o glossário e o tradutor** (glossário lido uma vez e guardado; sem o recurso, devolve o
  texto igual e todas as palavras em `unknown`).
- [ ] **Step 4: Rodar** — Expected: PASS; suíte verde.
- [ ] **Step 5: Commit** "Estúdio: tradutor português → inglês com glossário".

### Task 4: Operações do Estúdio no núcleo

**Files:**
- Create: `src/core/StudioOps.h`, `src/core/StudioOps.cpp`; Modify: `src/core/CMakeLists.txt`
- Test: `tests/tst_studioops.cpp`

**Interfaces:**
- Consumes: `compositeFrame` (Composite.h), `beginStructureEdit`/`pushStructureEdit`, `defaultTagColor`.
- Produces:
  ```cpp
  struct StudioTake { QString name; QString source; std::vector<QImage> frames; int frameMs = 100;
                      std::optional<double> charged; };            // frames do tamanho do sprite
  QImage studioBaseImage(const Sprite& s, int frame);               // camadas visíveis, sem a de referência
  QRect characterBounds(const QImage& img);                         // alfa > 0; nulo se vazia
  QRect aiCropRect(const QImage& base, int maxSide = 256);          // nulo se vazio ou não cabe
  QImage cropPadded(const QImage& img, const QRect& r);             // fora da imagem = transparente
  QImage placeResult(const QImage& result, const QRect& crop, QSize canvas); // centra no recorte, corta o que sai
  QImage snapToPalette(const QImage& img, const QList<QRgb>& palette);
  QString studioTagName(const QString& action, const std::vector<FrameTag>& tags);
  int addTakeToProject(Document& doc, const StudioTake& take, int currentLayer, QString* tagName); // −1 = nada
  ```
Regras: margem do recorte = `max(4, 25% do maior lado do personagem)` em cada lado, reduzida até o recorte caber
em `maxSide`; personagem maior que `maxSide` → nulo. `snapToPalette`: alfa < 128 → transparente; senão a cor
opaca mais perto da paleta (distância RGB ponderada 2,4,3); paleta vazia → só o alfa vira 0/255.
`studioTagName`: tira acentos, minúsculas, espaços → `_`, só `[a-z0-9_]`, até 32 caracteres, vazio →
"animacao", repetido → `_2`, `_3`… `addTakeToProject`: quadros novos no fim com `take.frameMs`; imagem na
`currentLayer` se for camada de pixels (não grupo, não referência, não tilemap), senão numa camada nova "Animação"
no topo; demais camadas vazias nesses quadros; tag `[primeiro, último]` com `defaultTagColor(n)`; um passo
"Adicionar animação 'nome'"; respeita o limite de quadros do sprite (passar dele → −1, nada muda).

- [ ] **Step 1: Escrever os testes** (`artlab_add_test(studioops)`):
  - `cropAtEdgeRoundTrip`: sprite 80×80 com personagem em x 0–19, y 50–79 → `aiCropRect` contém o personagem;
    `placeResult(cropPadded(base, r), r, {80,80}) == base`.
  - `cropLargeSpriteSmallCharacter`: tela 300×200, personagem 40×60 no meio → recorte ≤ 256 e contém o personagem.
  - `cropTooBig`: personagem 260×10 → nulo; imagem vazia → nulo.
  - `placeResultCentersDifferentSize`: resultado 10×10 num recorte 20×20 em (5,5) → pixel (0,0) do resultado vai
    para (10,10) da tela.
  - `snapsToPalette`: `qRgba(250,10,10,200)` com paleta {preto, vermelho} → vermelho opaco; alfa 100 → 0.
  - `tagNames`: "Correr rápido" → "correr_rapido"; com tag "andar" existente, "andar" → "andar_2"; "" → "animacao".
  - `addsFramesLayerTagAndOneUndo`: sprite 2 quadros, 1 camada; tomada de 3 quadros 120 ms → 5 quadros, cels 2–4 =
    as imagens, durações 120, tag "andar" 2–4, quadros 0–1 iguais a antes; `undo()` volta a 2 quadros sem tag.
  - `usesNewLayerWhenCurrentIsGroupOrReference`: camada atual de referência → camada nova "Animação" no topo
    recebe as imagens.
- [ ] **Step 2: Rodar** `ctest --preset dev -R studioops` — Expected: FAIL.
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar** — Expected: PASS; suíte verde.
- [ ] **Step 5: Commit** "Estúdio: recorte, paleta, tomadas e Adicionar ao projeto".

### Task 5: Cliente de rede do PixelLab

**Files:**
- Create: `src/ui/PixelLabClient.h`, `src/ui/PixelLabClient.cpp`, `tests/TestApiServer.h`
- Modify: `src/ui/CMakeLists.txt`
- Test: `tests/tst_pixellabclient.cpp`

**Interfaces:**
- Consumes: Task 2 (`AnimationRequest`, `requestBody`, `endpointPath`, `parseJob`, `parseBalance`,
  `pixelLabHttpError`).
- Produces:
  ```cpp
  class PixelLabClient : public QObject {
  public:
      explicit PixelLabClient(QObject* parent = nullptr);
      void setBaseUrl(const QUrl& base);   // padrão https://api.pixellab.ai/v2/
      void setApiKey(const QString& key);
      void setPollInterval(int ms);        // padrão 3000
      void setTimeout(int ms);             // padrão 600000
      void fetchBalance();                 // GET balance
      bool startAnimation(const AnimationRequest& r); // false se ocupado ou sem chave
      void cancel();                       // DELETE background-jobs/{id}; emite cancelled()
      bool isBusy() const; int elapsedSeconds() const;
  signals:
      void balanceReady(const PixelLabBalance& b); void balanceFailed(const QString& message);
      void progress(int elapsedSeconds);
      void animationReady(const PixelLabJob& job); void animationFailed(const QString& message);
      void cancelled();
  };
  ```
`TestApiServer` (teste): lê o pedido inteiro (cabeçalhos + `Content-Length`), guarda método, caminho, cabeçalhos e
corpo de cada pedido, e responde por rota `"MÉTODO /caminho"` com uma fila de respostas `{status, body}` (a última
se repete) ou fica calado se a rota tiver `respond=false`.

- [ ] **Step 1: Escrever os testes** (`artlab_add_test(pixellabclient UI)`; intervalo de consulta 20 ms):
  - `sendsBearerAndBody`: `POST /v2/animate-with-text-v3` recebe `Authorization: Bearer pl-k` e o JSON do pedido.
  - `pollsUntilCompleted`: submit → `GET /v2/background-jobs/j1` responde processing, processing, completed com 2
    imagens → um `animationReady` com 2 imagens; `progress` emitido; `!isBusy()` no fim.
  - `failedJobMessage`: completed com status failed e detail "boom" → `animationFailed` contém "boom".
  - `httpErrorsOnSubmit`: 401/402/429 → as mensagens da Task 2.
  - `toleratesTwoPollErrors`: duas consultas 500 e depois completed → sucesso; quatro 500 seguidas → falha
    "Perdi a conexão com o PixelLab durante a geração.".
  - `timesOut`: `setTimeout(100)` e servidor sempre processing → falha "O PixelLab demorou demais (mais de 10
    minutos). Tente de novo.".
  - `cancelSendsDelete`: cancelar durante a consulta → `DELETE /v2/background-jobs/j1` e `cancelled()`; nenhum
    `animationReady` depois.
  - `balance`: `GET /v2/balance` → `balanceReady` com remaining.
  - `noKeyRefuses`: sem chave → `startAnimation` false e nenhum pedido.
  - `noServer`: porta fechada → "Não foi possível falar com o PixelLab. Verifique a internet."
- [ ] **Step 2: Rodar** `ctest --preset dev -R pixellabclient` — Expected: FAIL.
- [ ] **Step 3: Implementar** (QNetworkAccessManager; cabeçalhos `Authorization`, `Content-Type:
  application/json`, `User-Agent: ArtLab/<versão>`; uma tarefa por vez; o tempo conta do envio).
- [ ] **Step 4: Rodar** — Expected: PASS; suíte verde.
- [ ] **Step 5: Commit** "Estúdio: cliente do PixelLab com tarefas em segundo plano".

### Task 6: Preferências › IA

**Files:**
- Modify: `src/ui/PreferencesDialog.h`, `src/ui/PreferencesDialog.cpp`
- Test: `tests/tst_preferencesdialog.cpp`

**Interfaces:**
- Consumes: `ApiKeyStore` (Task 1), `PixelLabClient` (Task 5).
- Produces: `void PreferencesDialog::setAiServices(ApiKeyStore* keys, PixelLabClient* client);` (cria a aba "IA")
  e `void showAiTab();`. As Preferências passam a ter abas "Aparência" (o conteúdo de hoje) e "IA".

Aba IA: título "PixelLab"; texto "Cole a chave da sua conta do PixelLab (pixellab.ai › Conta › API). As gerações
saem do seu plano."; campo `ai-key` (senha, placeholder "Cole aqui a chave do PixelLab"); botões `ai-test`
("Testar") e `ai-forget` ("Esquecer chave"); rótulo `ai-status`. Testar usa a chave digitada (cliente próprio do
diálogo com o mesmo endereço base) e mostra "Funciona! Restam N gerações." ou a mensagem de erro. Aplicar grava a
chave digitada (se mudou); Esquecer apaga na hora e limpa o campo. Status inicial: "Chave salva no cofre do
sistema." / "Sem cofre de senhas: a chave vale até fechar o ArtLab." / "Nenhuma chave.".

- [ ] **Step 1: Testes** (`ApiKeyStore` com `memoryBackend()`, `TestApiServer` para o Testar):
  `aiTabSavesKeyOnApply`, `aiTestShowsBalance` ("Funciona! Restam 450 gerações."), `aiTestShowsError` (401),
  `aiForgetClears`, `withoutServicesNoAiTab`; os testes atuais de Aparência continuam passando.
- [ ] **Step 2: Rodar** `ctest --preset dev -R preferencesdialog` — Expected: FAIL.
- [ ] **Step 3: Implementar.** O cliente de teste do diálogo herda o endereço base do cliente recebido
  (`PixelLabClient::baseUrl()` — acrescentar o getter).
- [ ] **Step 4: Rodar** — Expected: PASS; suíte verde.
- [ ] **Step 5: Commit** "Estúdio: Preferências › IA com a chave do PixelLab".

### Task 7: O widget Estúdio de Animação

**Files:**
- Create: `src/ui/AnimationStudio.h`, `src/ui/AnimationStudio.cpp`, `src/ui/StudioWidgets.h`,
  `src/ui/StudioWidgets.cpp` (`StudioPreview`: toca uma lista de quadros em laço no tempo dado, ampliada inteira,
  fundo xadrez; `TakesList`: QListWidget com miniatura e "nome · origem · Nq")
- Modify: `src/ui/CMakeLists.txt`
- Test: `tests/tst_animationstudio.cpp`

**Interfaces:**
- Consumes: Tasks 1–5.
- Produces:
  ```cpp
  class AnimationStudio : public QWidget {
  public:
      AnimationStudio(ApiKeyStore* keys, PixelLabClient* client, QWidget* parent = nullptr);
      void setDocument(Document* doc);       // limpa tomadas e esquece resultado pendente
      void setCurrentLayer(int layer);
      bool hasPendingWork() const;            // tomadas não adicionadas ou geração rodando
      const std::vector<StudioTake>& takes() const;
      std::function<bool(const QString& text)> confirmCost; // padrão: caixa Gerar/Cancelar + "Não perguntar de
                                                            // novo nesta sessão"
      std::function<void(const QString& message)> showError;
  signals:
      void keyRequested();                    // botão "Chave…"
      void framesAdded(int firstNewFrame);
  };
  ```
Layout e nomes (objectName): barra do alto com `studio-balance` ("PixelLab: N gerações"; escondido sem chave) e
`studio-key` ("Chave…"); coluna esquerda "Quadro base" `studio-base-frame` (1…quadros) e a imagem do quadro base;
centro `studio-preview`; coluna direita "Ações" com os chips `studio-action-<id>` (exclusivos, desmarcáveis)
`parado` Parado/"idle breathing", `andar` Andar/"walking", `correr` Correr/"running", `pular` Pular/"jumping",
`atacar` Atacar/"sword attack", `rolar` Rolar/"rolling", `esquivar` Esquivar/"dodging", `dano` Levar
dano/"getting hit", `morrer` Morrer/"dying and falling down", `comemorar` Comemorar/"celebrating victory";
"Texto livre (IA)" `studio-prompt` (português, placeholder "Ex.: lançando uma bola de fogo"); "Vai para o PixelLab
assim:" `studio-english` (editável; reescrito com `translatePrompt` a cada mudança do português); `studio-unknown`
("Não sei traduzir: a, b — confira o inglês"; escondido sem desconhecidas); `studio-frames`; `studio-model`
("v3 (mais rápido)" / "PixMiniMax"); `studio-ms` (padrão 100); `studio-enhance` "Melhorar o texto";
`studio-snap` "Prender às cores do sprite" (ligado); `studio-generate-ai` ("Gerar com IA — ≈ N gerações" ou
"Gerar com IA"); `studio-ai-reason` (motivo quando desligado: sem chave, quadro vazio, sem ação, limite);
`studio-progress` ("Gerando… m:ss" + `studio-cancel`); embaixo `studio-takes`, `studio-add` ("Adicionar ao
projeto"), `studio-regenerate` ("Gerar de novo", só em tomada da IA), `studio-delete` ("Apagar").

Regras: a ação enviada é o inglês do campo; vazio → a do chip marcado. Nome da tomada: o id do chip, ou as 3
primeiras palavras do português. `studio-frames` segue o modelo (v3 4–16 passo 2, padrão 8; PMM 4–40 passo 4) e
é ajustado ao trocar. Ao gerar: `confirmCost` com "Gerar \"<ação>\" com o PixelLab (<N> quadros, <modelo>)?
Custo: ≈ <C> geração(ões) | informado ao terminar. Saldo: <S> gerações."; recorte `aiCropRect`; resultado →
`snapToPalette` (se ligado, com a paleta do sprite) → `placeResult` → tomada nova selecionada, com `charged`;
saldo atualizado. Resultado que chega depois de `setDocument` é ignorado. "Gerar de novo" repete o pedido guardado
da tomada. Adicionar → `addTakeToProject`, tira a tomada e emite `framesAdded`.

- [ ] **Step 1: Testes** (`artlab_add_test(animationstudio UI)`; `ApiKeyStore` com `memoryBackend()`,
  `TestApiServer`, `confirmCost` que aceita e conta, `showError` que guarda):
  `translatesPromptLive` (digitar "pula e gira no ar" → `studio-english` = "jumps and spins in the air");
  `unknownWordsWarned`; `noKeyDisablesAi` (motivo com "Preferências › IA"); `chipUsedWhenTextEmpty` (corpo do
  pedido com action "walking"); `generatesTakeFromServer` (2 imagens 20×20 → tomada de 2 quadros do tamanho do
  sprite, posicionada no recorte, cores da paleta); `declinedCostSendsNothing`; `addToProject` (quadros e tag
  criados, tomada some, `framesAdded`); `resultAfterDocumentSwitchIgnored`; `framesFollowModel` (PMM → 8 vira 8,
  passo 4; 10 em v3 → PMM vira 12); `cancelStopsProgress`; `deleteTake`.
- [ ] **Step 2: Rodar** `ctest --preset dev -R animationstudio` — Expected: FAIL.
- [ ] **Step 3: Implementar `StudioWidgets` e `AnimationStudio`.**
- [ ] **Step 4: Rodar** — Expected: PASS; suíte verde.
- [ ] **Step 5: Commit** "Estúdio: área com prévia, tomadas e IA por texto".

### Task 8: Janela — modo Desenhar | Animar, F6, confirmações e README

**Files:**
- Modify: `src/ui/MainWindow.h`, `src/ui/MainWindow.cpp`, `src/ui/StartupOptions.h` (opção de teste), `README.md`
- Test: `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: Tasks 1, 5, 6, 7.
- Produces: `AnimationStudio* MainWindow::studio() const; ApiKeyStore* apiKeys() const; PixelLabClient*
  pixelLab() const; void setStudioMode(bool on); bool studioMode() const;` hook
  `std::function<bool()> askDiscardStudioWork;` e em `MainWindowOptions`: `bool memoryKeyStore = false;`
  (testes: cofre só na memória).

Regras: menu novo **Janela** (antes de Ajuda) com a ação marcável "Estúdio de Animação" (F6, entra no registro de
atalhos pelo caminho do menu). No canto direito da barra de menus, à esquerda do botão de tema, os botões
marcáveis exclusivos `mode-draw` "Desenhar" e `mode-animate` "Animar". Entrar: termina a interação do canvas, para
a reprodução, guarda `saveState()`, esconde docks e a barra de ferramentas, troca o widget central (canvas ou
TouchShell) pelo Estúdio com `takeCentralWidget`; sair desfaz (restaura o widget central e `restoreState`) e volta
o foco ao canvas. O Estúdio recebe `setDocument` em `setDocument()` e a camada atual do painel Camadas.
`framesAdded` → a timeline e o canvas vão para o primeiro quadro novo; a barra de status mostra "Animação 'nome'
adicionada (N quadros).". "Chave…" e as Preferências abrem com `setAiServices`; "Chave…" abre já na aba IA.
`maybeSave()` (abrir, novo, importar como projeto, fechar) começa perguntando `askDiscardStudioWork` quando
`studio()->hasPendingWork()`; descartar cancela a geração. Padrão do gancho: caixa "O Estúdio de Animação tem
tomadas que não foram para o projeto ou uma geração em andamento. Descartar?" com Descartar/Cancelar.
README: seção "Estúdio de Animação" (como entrar, a chave do PixelLab em Preferências › IA e que as gerações saem
do plano de cada um, a tradução automática, Adicionar ao projeto) e a linha do F6 na tabela de atalhos, se houver.

- [ ] **Step 1: Testes** (`MainWindowOptions{.memoryKeyStore = true}`): `studioModeSwapsCentralAndRestores`
  (central vira o Estúdio, docks escondidos; sair → canvas central e docks visíveis como antes);
  `f6TogglesStudio`; `modeButtonsFollow`; `studioGetsNewDocument` (abrir outro sprite → Estúdio sem tomadas);
  `pendingWorkAsksBeforeNew` (com tomada pendente e gancho recusando, `newSprite` devolve false);
  `framesAddedMovesTimeline`.
- [ ] **Step 2: Rodar** `ctest --preset dev -R mainwindow` — Expected: FAIL.
- [ ] **Step 3: Implementar e escrever o README.**
- [ ] **Step 4: Rodar a suíte inteira** `ctest --preset dev` — Expected: todos passam.
- [ ] **Step 5: Commit** "Estúdio: modo Animar na janela (F6) e README".

## Fechamento

- `cmake --build --preset dev` sem avisos novos; `ctest --preset dev` todo verde (79 + 6 testes novos).
- Revisão do branch inteiro (autorrevisão, sem subagente) contra o spec e o Review Focus.
- Merge no main e push (procedimento da sessão).
