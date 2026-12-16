# ArtLab — Fase 6: Distribuição — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Gerar automaticamente, a cada tag de versão, um zip portátil e um instalador para Windows e um AppImage para Linux, prontos para baixar no GitHub Releases.

**Architecture:** A versão vem só do `project()` do CMake. Regras de `install()` montam a árvore do programa; no Windows o script de deploy do Qt (`qt_generate_deploy_app_script`, que roda o `windeployqt`) e o `InstallRequiredSystemLibraries` completam a pasta; no Linux o `linuxdeploy` com o plugin Qt monta o AppImage. Um workflow `package.yml` compila em Release, testa, empacota, roda um teste de fumaça com o ambiente limpo e, em tag `v*`, publica a release.

**Tech Stack:** CMake 3.25+, Qt 6.8.3, MSVC 2022, Inno Setup 6, linuxdeploy + linuxdeploy-plugin-qt, GitHub Actions, Python 3 + Pillow (ícone).

**Spec:** `docs/superpowers/specs/2026-12-16-artlab-design.md` (seção 7, Distribuição)

## Global Constraints

- Versão: única fonte é `project(ArtLab VERSION 0.1.0)`; o código recebe `ARTLAB_VERSION` ("0.1.0"); `QApplication::applicationVersion()` = essa string.
- Tag de release: `v<versão>`. Tag diferente → o workflow falha antes de publicar, com `A tag %1 não bate com a versão do projeto %2.`
- Arquivos publicados: `ArtLab-<versão>-windows-x64.zip`, `ArtLab-<versão>-setup-x64.exe`, `ArtLab-<versão>-x86_64.AppImage`. Título da release: `ArtLab <versão>`.
- Zip do Windows: uma pasta `ArtLab/` com `artlab.exe` na raiz dela, DLLs do Qt e do runtime do Visual C++ ao lado, e `licenses/`.
- Instalador (Inno Setup 6): idioma português do Brasil; por usuário por padrão (`PrivilegesRequired=lowest`, `PrivilegesRequiredOverridesAllowed=dialog`); atalho "ArtLab" no menu Iniciar; atalho na área de trabalho opcional; associa `.pxa` como "Projeto do ArtLab"; desinstalador.
- AppImage: compilado no `ubuntu-22.04` (roda em distros com glibc ≥ 2.35); plataforma xcb.
- `.desktop`: `Name=ArtLab`, `GenericName=Editor de pixel art`, `Comment=Desenhe e anime pixel art`, `Exec=artlab %f`, `Icon=artlab`, `Categories=Graphics;2DGraphics;RasterGraphics;`, `Terminal=false`.
- Licenças junto do programa (`licenses/`): `TERCEIROS.txt`, `LGPL-3.0.txt`, `GPL-3.0.txt` (Qt), `OFL-PixelifySans.txt`, `OFL-Jacquard24.txt`, `OFL-JacquardaBastarda9.txt`, `miniz-LICENSE.txt`.
- Menu **Ajuda** › **Sobre o ArtLab…**; título "Sobre o ArtLab"; texto:
  `ArtLab %1` / `Editor de pixel art e animação.` / (linha vazia) / `Feito com Qt %2 (LGPLv3).` / `Fontes Pixelify Sans, Jacquard 24 e Jacquarda Bastarda 9 (SIL Open Font License 1.1).` / `Compressão: miniz (MIT).` / `As licenças completas acompanham o programa, na pasta licenses.` — `%1` = versão, `%2` = `qVersion()`.
- Linha de comando: `artlab [arquivo]` abre o arquivo depois que a janela aparece; opções desconhecidas são ignoradas; caminho relativo vira absoluto. `--smoke-test` (oculta): mostra a janela, não oferece recuperação, ignora o arquivo e sai com código 0 depois de ~1 s.
- Mac: nada publicado (fora da v1); CMake com `MACOSX_BUNDLE` e o deploy do Qt valendo para Apple; workflow com a entrada do Mac comentada.

## Review Focus

1. **Windows sem o runtime do Visual C++ e sem Qt instalados**: o zip e o instalador abrem. → Task 4: o teste de fumaça roda com `PATH` só do sistema e confere `vcruntime140.dll` e `msvcp140.dll` na pasta.
2. **Abrir por duplo clique um arquivo em caminho com espaço e acento** (`C:\Users\João Silva\Desktop\herói.pxa`): abre. → teste na Task 1.
3. **Tag que não bate com a versão**: nada é publicado. → testes na Task 3; ordem dos jobs na Task 4.
4. **AppImage numa distro sem Qt**: o teste de fumaça não pode passar por achar o Qt do sistema. → Task 4: fumaça com `LD_LIBRARY_PATH`, `QT_PLUGIN_PATH` e `QML2_IMPORT_PATH` removidos.
5. **Teste de fumaça que trava num diálogo modal** (recuperação, erro): o CI fica parado. → Task 1 (smoke pula recuperação e ignora arquivo); Task 4 (`timeout-minutes` no passo).

---

## Estrutura de arquivos

```
src/ui/StartupOptions.h/.cpp      parseStartupOptions (linha de comando)
src/ui/MainWindow.h/.cpp          (modificado) Ajuda › Sobre o ArtLab…, gancho showAbout
src/app/main.cpp                  (modificado) versão, ícone, arquivo da linha de comando, --smoke-test
src/app/CMakeLists.txt            (modificado) ARTLAB_VERSION, .rc, MACOSX_BUNDLE, install, deploy
src/app/artlab.rc.in              ícone + VERSIONINFO do Windows
tools/gen_app_icon.py             gera resources/app/artlab.png e artlab.ico (--check)
resources/app/                    artlab.png (256×256), artlab.ico (16–256)
packaging/check_version.cmake     confere tag × versão
packaging/licenses/               TERCEIROS.txt, LGPL-3.0.txt, GPL-3.0.txt
packaging/linux/artlab.desktop
packaging/linux/make-appimage.sh  AppImage a partir de um build Release
packaging/windows/artlab.iss      instalador Inno Setup
packaging/windows/make-packages.ps1  zip + instalador a partir de um build Release
CMakePresets.json                 (modificado) preset release
.github/workflows/package.yml     pacotes, fumaça e release
README.md                         (modificado) baixar, instalar, gerar versão, Mac depois
tests/tst_startupoptions.cpp
```

---

### Task 1: Versão, linha de comando e "Sobre"

**Files:**
- Create: `src/ui/StartupOptions.h`, `src/ui/StartupOptions.cpp`, `tests/tst_startupoptions.cpp`
- Modify: `src/ui/CMakeLists.txt`, `src/ui/MainWindow.h/.cpp`, `src/app/main.cpp`, `src/app/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Produces:
```cpp
struct StartupOptions { QString file; bool smokeTest = false; };
StartupOptions parseStartupOptions(const QStringList& arguments); // arguments[0] = programa
// MainWindow
std::function<void(const QString& title, const QString& text)> showAbout; // padrão: QMessageBox::about
```
- `ARTLAB_VERSION` como definição de compilação de `artlab_ui` (os testes enxergam) a partir de `PROJECT_VERSION`.

- [ ] **Step 1: Testes que falham**

```cpp
// tst_startupoptions
void noArguments()        { /* {"artlab"} → file vazio, smokeTest false */ }
void fileArgument()       { /* {"artlab", "/tmp/a.pxa"} → "/tmp/a.pxa" */ }
void relativeBecomesAbsolute() { /* {"artlab", "a.pxa"} → QDir::current().absoluteFilePath("a.pxa") */ }
void spacesAndAccents()   { /* {"artlab", "<abs>/João Silva/herói.pxa"} → igual, intacto */ }
void smokeTestFlag()      { /* {"artlab", "--smoke-test", "a.pxa"} → smokeTest true, file absoluto */ }
void unknownOptionsIgnored() { /* {"artlab", "--qualquer", "-x", "a.pxa"} → file absoluto de a.pxa */ }
// tst_mainwindow
void aboutShowsVersionAndLicenses() { /* aciona "Sobre o ArtLab…" → gancho recebe "Sobre o ArtLab" e texto com "ArtLab " ARTLAB_VERSION, qVersion(), "SIL Open Font License 1.1", "miniz (MIT)" */ }
void openFileWithAccentsFromCommandLine() { /* salva um .pxa em "<tmp>/João Silva/herói.pxa"; parseStartupOptions + openFile → aberto, título "herói.pxa — ArtLab" (formato do título atual) */ }
// menusHaveExactTexts: barra = Arquivo, Editar, Imagem, Quadro, Ver, Ajuda; "Sobre o ArtLab…" existe; o menu Ver é achado pelo texto.
```

- [ ] **Step 2: Rodar e ver falhar** — `cmake --preset dev && cmake --build --preset dev` → Expected: falha de compilação (`StartupOptions.h` não existe).
- [ ] **Step 3: Implementar.** `parseStartupOptions` com `QCommandLineParser` (`parse`, não `process`; opção `smoke-test` com `HiddenFlag`; `setOptionsAfterPositionalArgumentsMode` padrão); primeiro argumento posicional = arquivo, `QFileInfo(...).absoluteFilePath()`; erro de opção desconhecida não impede pegar o posicional (se `parse` falhar, filtra os argumentos que começam com `-` e usa o primeiro restante). `main.cpp`: `setApplicationVersion(ARTLAB_VERSION)`; com `smokeTest` mostra a janela e sai com 0 por `QTimer::singleShot(1000, …)`, sem `offerRecovery` e sem abrir arquivo; sem smoke, `singleShot(0)` oferece recuperação e só depois abre o arquivo (se houver) — assim o `openFile` pergunta sobre o trabalho recuperado antes de trocá-lo, e nada se perde.
- [ ] **Step 4: Rodar e ver passar** — `cmake --build --preset dev && ctest --preset dev` → Expected: `100% tests passed`.
- [ ] **Step 5: Commit** — `git commit -m "App: version, command-line file, smoke test mode and About"`

### Task 2: Ícone do programa

**Files:**
- Create: `tools/gen_app_icon.py`, `resources/app/artlab.png`, `resources/app/artlab.ico`, `src/app/artlab.rc.in`
- Modify: `src/ui/CMakeLists.txt` (recursos `app/*.png`), `src/app/main.cpp`, `src/app/CMakeLists.txt`, `tests/tst_themeassets.cpp`

**Interfaces:**
- Produces: recurso `:/app/artlab.png` (256×256); `resources/app/artlab.ico` com 16, 32, 48, 64, 128 e 256 px.

Arte 16×16 (escala inteira com vizinho mais próximo para cada tamanho; 48 = 16×3): quadrado escuro `#171311` com borda `#4f443b` e cantos cortados, caveira osso `#ecdfcc` com sombra `#ab9d8b`, olhos acesos `#f2a43c` com brilho `#ffd27a`. `--check` compara com os arquivos do repositório e imprime `sem diferenças`; `--preview arquivo` grava os tamanhos lado a lado.

- [ ] **Step 1: Testes que falham** — em `tst_themeassets`: `appIconPresent` (`:/app/artlab.png` 256×256, cantos transparentes, centro opaco, ≤ 8 cores distintas — prova o vizinho mais próximo).
- [ ] **Step 2: Rodar e ver falhar** → Expected: FAIL (recurso não existe).
- [ ] **Step 3: Implementar.** Gerador; recursos no `qt_add_resources`; `QApplication::setWindowIcon(QIcon(":/app/artlab.png"))` em `main.cpp`; no `WIN32`, `configure_file(artlab.rc.in …)` com `ICON` e `VERSIONINFO` (versões a partir de `PROJECT_VERSION_MAJOR/MINOR/PATCH`, textos ASCII: `ProductName "ArtLab"`, `FileDescription "ArtLab - editor de pixel art"`, `OriginalFilename "artlab.exe"`).
- [ ] **Step 4: Rodar e ver passar** — `python3 tools/gen_app_icon.py --check resources/app` → `sem diferenças`; `ctest --preset dev` → `100% tests passed`; conferir a prévia a olho.
- [ ] **Step 5: Commit e CI** — `git commit -m "App icon and Windows version resource"`; CI verde nos dois sistemas (o `.rc` só compila no Windows).

### Task 3: Instalação e pacotes

**Files:**
- Create: `packaging/check_version.cmake`, `packaging/licenses/{TERCEIROS.txt,LGPL-3.0.txt,GPL-3.0.txt}`, `packaging/linux/artlab.desktop`, `packaging/linux/make-appimage.sh`, `packaging/windows/artlab.iss`, `packaging/windows/make-packages.ps1`
- Modify: `CMakePresets.json`, `src/app/CMakeLists.txt`, `tests/CMakeLists.txt`, `.gitignore`

**Interfaces:**
- `cmake -DTAG=<tag> -DVERSION=<versão> -P packaging/check_version.cmake` → sai com erro e a mensagem das Global Constraints se `TAG != "v${VERSION}"`.
- Presets `release` (configure, build, test): Ninja, `CMAKE_BUILD_TYPE=Release`, `build/release`, teste com `QT_QPA_PLATFORM=offscreen`.
- `packaging/linux/make-appimage.sh <build-dir> <saida>` → `<saida>/ArtLab-<versão>-x86_64.AppImage`. Usa `QT_ROOT` (ou `QT_ROOT_DIR`) para o `qmake`; baixa `linuxdeploy` e o plugin Qt (`continuous`) para `<build-dir>/tools` se não existirem; `APPIMAGE_EXTRACT_AND_RUN=1`.
- `packaging/windows/make-packages.ps1 -BuildDir <dir> -OutDir <saida>` → zip e instalador; lê a versão do `CMakeCache.txt` (`CMAKE_PROJECT_VERSION`); `iscc /DAppVersion=… /DSourceDir=… /O<saida>`.

Instalação: Windows — `CMAKE_INSTALL_BINDIR` = `.`, runtime do MSVC por `InstallRequiredSystemLibraries`, deploy por `qt_generate_deploy_app_script(TARGET artlab OUTPUT_SCRIPT … NO_UNSUPPORTED_PLATFORM_ERROR)` + `install(SCRIPT …)` (também em Apple), licenças em `licenses/`. Linux — `bin/artlab`, `share/applications/artlab.desktop`, `share/icons/hicolor/256x256/apps/artlab.png`, `share/doc/artlab/licenses/`. Textos LGPL/GPL: cópia literal dos textos da FSF.

- [ ] **Step 1: Testes que falham** — em `tests/CMakeLists.txt`: `version_tag_matches` (`-DTAG=v${PROJECT_VERSION}` passa), `version_tag_mismatch` (`-DTAG=v9.9.9`, `PASS_REGULAR_EXPRESSION "A tag v9.9.9 não bate com a versão do projeto ${PROJECT_VERSION}."`), `version_tag_without_v` (`-DTAG=${PROJECT_VERSION}`, `WILL_FAIL`).
- [ ] **Step 2: Rodar e ver falhar** — `cmake --preset dev && ctest --preset dev -R version_tag` → Expected: falham (script não existe).
- [ ] **Step 3: Implementar** os arquivos acima.
- [ ] **Step 4: Verificar** — `ctest --preset dev` → `100% tests passed`; no Linux local: `cmake --preset release && cmake --build --preset release && ctest --preset release` → `100% tests passed`; `packaging/linux/make-appimage.sh build/release dist` → gera o AppImage; `env -u LD_LIBRARY_PATH -u QT_PLUGIN_PATH xvfb-run -a dist/ArtLab-0.1.0-x86_64.AppImage --appimage-extract-and-run --smoke-test; echo $?` → `0`; listar o AppImage extraído: `usr/bin/artlab`, `usr/plugins/platforms/libqxcb.so`, `usr/share/doc/artlab/licenses/` com os 7 arquivos.
- [ ] **Step 5: Commit** — `git commit -m "Packaging: install rules, AppImage, Windows zip and installer scripts"`

### Task 4: Workflow de pacotes e release

**Files:**
- Create: `.github/workflows/package.yml`
- Modify: `README.md`

Gatilhos: `push` de tags `v*`; `push` em qualquer branch que mexa em `packaging/**`, `.github/workflows/package.yml`, `CMakeLists.txt`, `CMakePresets.json`, `src/app/**`, `resources/app/**`; `workflow_dispatch`.

Jobs:
- `package` (matriz `windows-2022` / `ubuntu-22.04`; entrada `macos-14` comentada com o que falta): em tag, `check_version.cmake` primeiro; Qt 6.8.3; preset `release`; `ctest --preset release --output-on-failure`; empacota; **fumaça com timeout de 5 min** — Linux: `env -u LD_LIBRARY_PATH -u QT_PLUGIN_PATH -u QML2_IMPORT_PATH xvfb-run -a <AppImage> --appimage-extract-and-run --smoke-test`; Windows: confere `vcruntime140.dll` e `msvcp140.dll` na pasta, roda `ArtLab\artlab.exe --smoke-test` com `PATH` só do sistema e `QT_PLUGIN_PATH` vazio, instala o setup em silêncio (`/VERYSILENT /CURRENTUSER /DIR=<tmp>`) e roda o `artlab.exe` instalado com `--smoke-test`; código de saída ≠ 0 falha o job; `upload-artifact` dos pacotes.
- `release` (só em tag `v*`, `needs: package`, `permissions: contents: write`): baixa os artefatos e roda `gh release create "$GITHUB_REF_NAME" <arquivos> --title "ArtLab <versão>" --generate-notes`.

README: seção "Baixar" (Releases; zip portátil, instalador, AppImage com `chmod +x`), "Gerar uma versão" (subir `project(… VERSION …)`, `git tag v<versão>`, `git push origin v<versão>`), "Mac depois" (o que falta: entrada da matriz, `.icns`, assinatura).

- [ ] **Step 1: Escrever o workflow e o README.**
- [ ] **Step 2: Verificar** — push do branch (o workflow roda porque mexe em `package.yml`) → Expected: `package` verde nos dois sistemas, `release` pulado; artefatos com os três arquivos de nome certo.
- [ ] **Step 3: Commit** — `git commit -m "CI: package workflow with smoke tests and release on tag"`

---

## Fora desta fase

Pacote para Mac, assinatura de código (Windows e Mac), atualização automática, Flatpak.
