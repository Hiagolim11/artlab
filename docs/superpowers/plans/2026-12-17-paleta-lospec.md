# Importar paleta do Lospec — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Arquivo › Importar paleta do Lospec…: baixa `https://lospec.com/palette-list/{slug}.json` e troca a paleta.

**Architecture:** `Lospec.h` (núcleo, só QtCore): nome a partir do texto digitado, URL e leitura do JSON. `LospecFetcher` (interface, Qt Network): baixa e devolve a paleta ou a mensagem de erro, com base de URL trocável para os testes. `LospecDialog` pede o nome; a janela liga tudo e aplica com `setPaletteColors`.

**Tech Stack:** C++20, Qt 6.8 Widgets + Network, Qt Test, CMake/Ninja.

**Spec:** `docs/superpowers/specs/2026-12-17-paleta-lospec-design.md`

## Global Constraints

- Textos pt-BR; objectNames em inglês. Ação "Importar paleta do Lospec…" (`lospec-palette`) no menu Arquivo, depois de "Importar paleta…".
- Mensagens exatamente como no spec; Desfazer "Importar paleta do Lospec".
- Nenhum teste acessa a internet: servidor HTTP local (`QTcpServer`) nos testes.
- Build e testes: `cmake --build --preset dev && ctest --preset dev`.

## Review Focus

- Link colado com barra final ou `.json` no fim: vira o nome certo.
- Resposta 200 com HTML (página de erro) em vez de JSON: mensagem de resposta estranha, paleta igual.
- Download que demora: a janela continua respondendo; trocar de documento cancela.
- Dois pedidos seguidos: o primeiro é cancelado, só o segundo aplica.
- Cor com 8 dígitos ou inválida no JSON: resposta estranha, nada aplicado.

---

### Task 1: Nome, URL e leitura do JSON

**Files:** Create `src/core/Lospec.h/.cpp`, `tests/tst_lospec.cpp`; Modify `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces: `QString lospecSlug(const QString& input);` ("" se inválido); `QUrl lospecUrl(const QString& slug, const QUrl& base = QUrl(QStringLiteral("https://lospec.com/palette-list/")));`; `struct LospecPalette { QString name; QList<QRgb> colors; };`; `std::optional<LospecPalette> parseLospecJson(const QByteArray& json, QString* error);`.

- [ ] **Step 1: Testes que falham** (tst_lospec):
  - `slugFromInput`: "pico-8"→"pico-8"; " PICO-8 "→"pico-8"; "https://lospec.com/palette-list/pico-8"→"pico-8"; "lospec.com/palette-list/sweetie-16/"→"sweetie-16"; "https://lospec.com/palette-list/pico-8.json"→"pico-8"; "endesga 32"→""; ""→""; "../x"→"".
  - `urlFromSlug`: `lospecUrl("pico-8")` = "https://lospec.com/palette-list/pico-8.json"; com base "http://127.0.0.1:5000/p/" → "http://127.0.0.1:5000/p/pico-8.json".
  - `parsesColors`: `{"name":"PICO-8","colors":["000000","#1D2B53"]}` → nome "PICO-8", cores {0xff000000, 0xff1d2b53}.
  - `rejectsBadJson`: "<html>" → nullopt, erro "O Lospec mandou uma paleta que o ArtLab não entendeu."; `colors` vazio → mesmo erro; cor "ff00ff00" (8 dígitos) → mesmo erro; 257 cores → "A paleta tem mais de 256 cores.".
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Core: Lospec slug, URL and palette JSON".

### Task 2: Download

**Files:** Create `src/ui/LospecFetcher.h/.cpp`, `tests/TestHttpServer.h`, `tests/tst_lospecfetcher.cpp`; Modify `CMakeLists.txt` (componente Network), `src/ui/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `lospecUrl`, `parseLospecJson`.
- Produces: `class LospecFetcher : QObject { void fetch(const QString& slug); void abort(); bool isBusy() const; void setBaseUrl(const QUrl&); signals: void finished(const LospecPalette&); void failed(const QString& message); }`; timeout 15 s (`setTransferTimeout`); User-Agent "ArtLab/" + versão. `TestHttpServer` (só testes): responde um status e corpo fixos e guarda o caminho pedido.

- [ ] **Step 1: Testes que falham** (tst_lospecfetcher):
  - `downloadsPalette`: servidor 200 com o JSON → `finished` com 2 cores; caminho pedido "/p/pico-8.json"; `isBusy()` false depois.
  - `notFoundMessage`: 404 → `failed("Não achei a paleta \"nada\" no Lospec.")`.
  - `noServerMessage`: base numa porta sem servidor → `failed("Não foi possível falar com o Lospec. Verifique a internet.")`.
  - `badBodyMessage`: 200 com "<html>" → `failed` com a mensagem de resposta estranha.
  - `secondFetchCancelsFirst`: dois `fetch` seguidos → um só `finished`, do segundo nome.
  - `abortStopsQuietly`: `fetch` + `abort()` → nenhum sinal em 300 ms.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Lospec download with Qt Network".

### Task 3: Diálogo e janela

**Files:** Create `src/ui/LospecDialog.h/.cpp`, `tests/tst_lospecdialog.cpp`; Modify `src/ui/MainWindow.h/.cpp`, `src/ui/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: `lospecSlug`, `LospecFetcher`, `setPaletteColors`.
- Produces: `LospecDialog(QWidget* parent = nullptr)`; `QString slug() const`; objectName `lospecSlug` (QLineEdit); MainWindow: gancho `std::function<QString()> askLospecSlug;` ("" = cancelou), `LospecFetcher* lospecFetcher() const`.

- [ ] **Step 1: Testes que falham.**
  - tst_lospecdialog `importEnabledOnlyForValidName`: título "Importar paleta do Lospec"; botão OK "Importar" desligado com campo vazio e com "a b"; ligado com o link de uma paleta; `slug()` = nome limpo.
  - tst_mainwindow `lospecImportReplacesPalette`: servidor local 200; `lospecFetcher()->setBaseUrl(...)`; gancho devolve "pico-8"; ação `lospec-palette` no menu Arquivo; esperar → paleta com as cores do servidor, `undoText()` "Importar paleta do Lospec", status com "importada (2 cores)".
  - tst_mainwindow `lospecErrorShown`: servidor 404 → `showError` com a mensagem; paleta igual.
  - tst_mainwindow `lospecCancelledByNewDocument`: download pendente (servidor que não responde) + `newSprite` → sem erro e sem troca de paleta.
- [ ] **Step 2–5:** ver falhar; implementar; ver passar + suíte; commit "Window: import a palette from Lospec".

## Fechamento

- `ctest --preset dev` verde; captura do diálogo; um teste manual de verdade contra o Lospec (pico-8) feito uma vez fora da suíte.
- README: uma linha sobre a importação do Lospec.
- Revisão final (self-review) e merge `--no-ff` no `main` com as linhas de atribuição.
