# ArtLab para Android Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O mesmo ArtLab compilado para Android (APK arm64), com um modo toque responsivo (celular em pé, deitado, tablet), gestos no canvas, arquivos pelo seletor do Android, compartilhar, e o APK na Release.

**Architecture:** Um só código. O núcleo ganha só utilidades de arquivo que valem em qualquer sistema (URI `content:`, gravação direta, exportação em memória/zip). A interface ganha um "modo toque" escolhido na criação da `MainWindow` (`MainWindowOptions`): em vez de docks, menu e barra de ferramentas, a janela usa um `TouchShell` que reaproveita os mesmos painéis, ações e canvas e se reorganiza pelo tamanho. Os gestos ficam numa máquina de estados pura (`TouchGestures`) que o `CanvasView` traduz. Tudo isso roda e é testado no desktop (offscreen); o que só existe no Android (JNI de compartilhar, seletor, ciclo de vida real) é isolado atrás de ganchos `std::function` e verificado por uma fumaça no emulador do CI.

**Tech Stack:** C++20, Qt 6.8.3 Widgets (desktop e Android), Qt Test, CMake/Ninja, Android SDK 34 + NDK 26.1.10909125 + JDK 17, Gradle (do Qt), Java só para compartilhar, GitHub Actions + android-emulator-runner.

**Spec:** `docs/superpowers/specs/2026-12-16-artlab-android-design.md` (complementa `docs/superpowers/specs/2026-12-16-artlab-design.md`).

## Global Constraints

- Qt 6.8.3, Widgets, mesmo código para desktop e Android; o `.pxa` não muda.
- Android: `minSdk 28`, `targetSdk 34`, ABI `arm64-v8a`, pacote `io.github.hiagolim11.artlab`, nome "ArtLab", `versionName` = versão do `project()`, `versionCode` = maior×10000 + menor×100 + correção (0.1.0 → 100).
- APK publicado: `ArtLab-<versão>-android-arm64.apk`.
- QSettings: `interface/modo` = `automatica` | `classica` | `toque` (padrão `automatica`); `interface/so_caneta` = bool (padrão false). Automática = toque só no Android.
- Arranjos (pixels lógicos da janela): **Tablet** se largura ≥ 900 e altura ≥ 600; senão **Deitado** se altura < 500 e largura ≥ 600; senão **Em pé**.
- Alvos de toque ≥ 48 px lógicos, espaço 8. Painel aberto: até 60% da altura (em pé), até 50% da largura (deitado).
- Gestos: toque com dois dedos (tudo solto em < 250 ms, nenhum dedo andou > 10 px) = Desfazer; três dedos = Refazer; o segundo dedo cancela a ação de um dedo em andamento sem entrada no desfazer.
- No Android, sem preferência salva, os efeitos começam em `Reduced`.
- Textos (pt-BR, exatos): "Interface", "Automática", "Clássica", "Toque", "Vale ao abrir o ArtLab de novo.", "Desenhar só com a caneta", "Compartilhar…", "Compartilhar", "Licenças…", "Confirmar", "Cancelar", "Não consegui abrir. Abra de novo por Abrir…".
- Desktop: com `interface/modo` ausente ou `classica`, a janela é exatamente a de hoje (todos os testes atuais continuam passando sem mudança).
- Build e testes do desktop: `export QT_ROOT=$HOME/Qt/6.8.3/gcc_64` antes de `cmake --preset dev` / `cmake --build --preset dev` / `ctest --preset dev`.
- Kit Android desta máquina: Qt em `$HOME/Qt/6.8.3/android_arm64_v8a`, SDK em `$HOME/Android/Sdk` (`ANDROID_SDK_ROOT`), NDK `$ANDROID_SDK_ROOT/ndk/26.1.10909125`. Sem emulador aqui (sem KVM): o APK roda só no CI.

## Review Focus

1. **Salvar por cima de um arquivo do Drive maior que o novo**: a gravação direta (sem temporário) precisa truncar; sobra de bytes velhos corromperia o `.pxa`. → teste `directWriteTruncatesLongerFile` na Task 2.
2. **Girar a tela com um painel aberto ou no meio de um traço**: o painel continua aberto no novo arranjo e o traço termina normalmente ao soltar. → testes `rotateKeepsOpenPanel` (Task 5) e `rotateDuringStrokeKeepsStroke` (Task 6).
3. **O Android mata o app logo depois de uma edição em segundo plano**: a cópia de recuperação é gravada ao suspender. → teste `suspendWritesRecoveryCopy` na Task 6.
4. **Mão apoiada na tela com "Desenhar só com a caneta"**: o dedo nunca pinta. → teste `penOnlyFingerPansWithoutPainting` na Task 4.
5. **Celular pequeno (320×568)**: todas as ferramentas alcançáveis (faixa rola) e o painel aberto não cobre mais de 60% da altura. → teste `smallPhoneToolsScrollAndSheetCapped` na Task 5.

---

## Estrutura de arquivos

| Arquivo | Responsabilidade |
|---|---|
| `src/core/FileIO.h/.cpp` (novo) | `isContentUri`, `displayFileName`, `writeFileBytes` (seguro com temporário, ou direto em URI `content:`) |
| `src/core/Export.h/.cpp` | + `ExportFile`, `renderExportFiles`, `zipExportFiles` (exportação em memória, para `.zip` e compartilhar) |
| `src/core/PxaFormat.cpp`, `src/core/Document.cpp` | usam `writeFileBytes` / `displayFileName` |
| `src/ui/UiMode.h/.cpp` (novo) | `InterfaceMode`, leitura/gravação em QSettings, `touchUi()` global, `MainWindowOptions` |
| `src/ui/TouchGestures.h/.cpp` (novo) | máquina de estados pura dos toques → ações (ferramenta, pinça, desfazer/refazer) |
| `src/ui/CanvasView.h/.cpp` | eventos de toque, `cancelInteraction()`, `setPenOnly()` |
| `src/core/StrokeSession.h/.cpp` | + `cancel()` |
| `src/ui/TouchLayout.h/.cpp` (novo) | `TouchLayout` e `chooseTouchLayout(QSize)` |
| `src/ui/TouchShell.h/.cpp` (novo) | a janela de toque: barra de cima, faixas de ferramentas e paleta, barra de contexto, abas e painel deslizante, coluna do tablet |
| `src/ui/TouchColorDialog.h/.cpp` (novo) | seletor de cor de toque; `pickColor()` escolhe entre ele e o `QColorDialog` |
| `src/ui/DialogPresentation.h/.cpp` (novo) | corpo rolável e tela cheia dos diálogos em tela pequena; Voltar fecha diálogo |
| `src/ui/LicensesDialog.h/.cpp` (novo) | Ajuda › Licenças… |
| `src/ui/AndroidShare.h/.cpp` (novo) | `shareFileWithAndroid()` via JNI (no desktop devolve false) |
| `src/ui/MainWindow.h/.cpp`, `src/ui/PreferencesDialog.*`, `src/ui/ThemeManager.*`, `src/ui/ExportDialog.*`, `src/ui/ColorSwatches.cpp`, `src/ui/PalettePanel.cpp`, `src/ui/NewSpriteDialog.cpp`, `src/app/main.cpp` | integração |
| `packaging/android/` (novo) | `AndroidManifest.xml`, `res/` (ícones, `xml/file_paths.xml`), `src/io/github/hiagolim11/artlab/ShareHelper.java`, `build.gradle` (dependência androidx.core), `make-apk.sh`, `version_code.cmake` |
| `tools/gen_app_icon.py` | + ícones do Android (`--android`) |
| `.github/workflows/package.yml`, `README.md` | job Android, fumaça no emulador, APK na Release |

---

### Task 1: APK do ArtLab (janela clássica) compilando para Android

**Files:**
- Create: `packaging/android/AndroidManifest.xml`, `packaging/android/build.gradle`, `packaging/android/res/mipmap-*/ic_launcher.png`, `packaging/android/res/mipmap-anydpi-v26/ic_launcher.xml`, `packaging/android/res/drawable/ic_launcher_foreground.png`, `packaging/android/res/values/ic_launcher_background.xml`, `packaging/android/version_code.cmake`, `packaging/android/make-apk.sh`
- Modify: `CMakeLists.txt`, `src/app/CMakeLists.txt`, `src/app/main.cpp`, `tools/gen_app_icon.py`, `tests/CMakeLists.txt`, `CMakePresets.json`

**Interfaces:**
- Produces: alvo `apk` no build Android; `packaging/android/make-apk.sh <build> <saída>` → `<saída>/ArtLab-<v>-android-arm64.apk`; no modo `--smoke-test`, `main.cpp` escreve `qInfo("artlab-smoke: ok")` antes de sair com 0.

- [ ] **Step 1: Instalar o kit Android nesta máquina** — cmdline-tools em `$HOME/Android/Sdk`, `sdkmanager "platform-tools" "platforms;android-34" "build-tools;34.0.0" "ndk;26.1.10909125"` (aceitar licenças), `aqt install-qt linux android 6.8.3 android_arm64_v8a -O $HOME/Qt`. Expected: `$HOME/Qt/6.8.3/android_arm64_v8a/bin/qt-cmake` existe; `$ANDROID_SDK_ROOT/ndk/26.1.10909125/source.properties` existe.
- [ ] **Step 2: Teste do código de versão** — `tests/CMakeLists.txt`: `add_test(NAME android_version_code COMMAND ${CMAKE_COMMAND} -DVERSION=0.1.0 -P ${CMAKE_SOURCE_DIR}/packaging/android/version_code.cmake)` com `PASS_REGULAR_EXPRESSION "versionCode=100$"`, e `android_version_code_big` com `-DVERSION=2.13.7` → `"versionCode=21307$"`. Rodar: `ctest --preset dev -R android_version` → Expected: FAIL (script não existe).
- [ ] **Step 3: `packaging/android/version_code.cmake`** — define `artlab_android_version_code(<versão> <var>)` (maior×10000+menor×100+correção) e, quando rodado com `-P -DVERSION=…`, imprime `versionCode=<n>`. Rodar o Step 2 → Expected: PASS.
- [ ] **Step 4: Ícones** — `tools/gen_app_icon.py --android packaging/android/res` gera `mipmap-{mdpi,hdpi,xhdpi,xxhdpi,xxxhdpi}/ic_launcher.png` (48/72/96/144/192, a caveira centralizada sobre `#14101c`, vizinho mais próximo) e `drawable/ic_launcher_foreground.png` (432×432, caveira em 288×288 no centro, fundo transparente); `--check` passa a conferir esses arquivos também. Expected: `python3 tools/gen_app_icon.py --check` → "sem diferenças".
- [ ] **Step 5: Projeto Android** — manifest a partir do modelo do Qt 6.8.3 (`$QT_ANDROID/src/android/templates/AndroidManifest.xml`) com `package`/`android:label="ArtLab"`, `android:icon="@mipmap/ic_launcher"`, orientação livre, e um `<provider androidx.core.content.FileProvider>` com autoridade `io.github.hiagolim11.artlab.share` e `@xml/file_paths` (usado na Task 8); `build.gradle` = modelo do Qt + `implementation 'androidx.core:core:1.13.1'`. Root `CMakeLists.txt`: `if(NOT ANDROID)` em volta de `add_subdirectory(tests)`. `src/app/CMakeLists.txt`: `qt_add_executable(artlab main.cpp)` no lugar de `add_executable`; no Android: `QT_ANDROID_PACKAGE_SOURCE_DIR`, `QT_ANDROID_VERSION_NAME`, `QT_ANDROID_VERSION_CODE` (de `version_code.cmake`), `QT_ANDROID_MIN_SDK_VERSION 28`, `QT_ANDROID_TARGET_SDK_VERSION 34`; regras `install()` só fora do Android. `main.cpp`: em `--smoke-test`, `qInfo("artlab-smoke: ok")` antes de `exit(0)`.
- [ ] **Step 6: `make-apk.sh`** — `qt-cmake` do kit Android com `-DQT_HOST_PATH=$QT_HOST_PATH -DANDROID_SDK_ROOT -DANDROID_NDK_ROOT -DQT_ANDROID_ABIS=arm64-v8a -DCMAKE_BUILD_TYPE=Release -G Ninja`, `cmake --build <build> --target apk`; assina com `apksigner`: se `ANDROID_KEYSTORE_BASE64` e `ANDROID_KEYSTORE_PASSWORD` existem, com essa chave (alias `artlab`); senão com uma chave de depuração gerada em `<build>/debug.keystore` (avisa "assinado com chave de depuração"). Saída: `<saída>/ArtLab-<v>-android-arm64.apk`.
- [ ] **Step 7: Verificar** — `packaging/android/make-apk.sh build/android dist` → Expected: o APK existe; `aapt2 dump badging` mostra `package: name='io.github.hiagolim11.artlab' versionCode='100' versionName='0.1.0'`, `sdkVersion:'28'`, `targetSdkVersion:'34'`, `application-label:'ArtLab'`, `native-code: 'arm64-v8a'`; `apksigner verify` → ok. Suite do desktop inteira verde.
- [ ] **Step 8: Commit** — `git commit -m "Android: build the APK (classic window) with icon and version code"`

### Task 2: Arquivos que funcionam com o seletor do Android

**Files:**
- Create: `src/core/FileIO.h`, `src/core/FileIO.cpp`, `tests/tst_fileio.cpp`
- Modify: `src/core/Export.h/.cpp`, `src/core/PxaFormat.cpp`, `src/core/Document.cpp`, `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_export.cpp` (ou o teste de exportação existente)

**Interfaces:**
- Produces:
  - `bool isContentUri(const QString& path);` — começa com `content:`
  - `QString displayFileName(const QString& path);` — fora de URI: `QFileInfo::fileName()`; em URI `content:`: último segmento decodificado (`%2F`, `%3A`…), depois do último `/` ou `:`
  - `enum class WriteMode { Safe, Direct }; WriteMode writeModeFor(const QString& path);` — `Direct` para URI `content:`
  - `bool writeFileBytes(const QString& path, const QByteArray& bytes, WriteMode mode);` — `Safe` = `QSaveFile`; `Direct` = `QFile` `WriteOnly|Truncate`, um único `write`, confere o tamanho
  - `struct ExportFile { QString name; QByteArray bytes; };`
  - `QList<ExportFile> renderExportFiles(const Sprite&, ExportKind, const ExportOptions&, const SheetOptions&, const QString& baseName, QString* error);` — Spritesheet → `{base.png, base.json}` (o JSON aponta para `base.png`); Gif → `{base.gif}`; PngSequence → `base_000.png`…; vazio + erro se `exportSizeError` não for vazio
  - `QByteArray zipExportFiles(const QList<ExportFile>& files);` — zip (miniz) com os arquivos na raiz

- [ ] **Step 1: Testes** — `tst_fileio`: `contentUriDetected` (`content://x` → true; `/tmp/a.pxa`, `C:/a.pxa` → false); `displayNameOfContentUri` (`content://com.android.externalstorage.documents/document/primary%3ADownload%2Fher%C3%B3i.pxa` → `herói.pxa`; `content://com.google.android.apps.docs.storage/document/acc%3D1%3Bdoc%3Dencoded%3Dabc` → não vazio); `displayNameOfPath` (`/a/b/c.pxa` → `c.pxa`); `writeModeForPaths`; `safeWriteWritesBytes`; `directWriteTruncatesLongerFile` (arquivo com 1000 bytes, `Direct` com 10 → arquivo tem exatamente os 10); `directWriteFailsOnMissingDir` (false). Na exportação: `renderSheetGivesPngAndJson` (2 arquivos, nomes `herói.png`/`herói.json`, JSON contém `"herói.png"`, PNG decodifica com o tamanho de `exportResultSize`), `renderSequenceNames` (3 quadros → `base_000.png`…`base_002.png`), `renderTooLargeFails` (vazio + erro), `zipHoldsAllFiles` (abrir com miniz: mesmos nomes e bytes).
- [ ] **Step 2: Rodar** → Expected: falha de compilação (FileIO.h não existe).
- [ ] **Step 3: Implementar** `FileIO.*` e as duas funções de exportação. `writeFileSafely` (Export.cpp) e o `QSaveFile` de `savePxa` passam a chamar `writeFileBytes(path, bytes, writeModeFor(path))` mantendo as mensagens de erro atuais; `Document::displayName()` usa `displayFileName`.
- [ ] **Step 4: Rodar** `ctest --preset dev` → Expected: tudo passa.
- [ ] **Step 5: Commit** — `git commit -m "Core: content URIs, direct writes and in-memory exports"`

### Task 3: Modo de interface, preferências de toque e efeitos do Android

**Files:**
- Create: `src/ui/UiMode.h`, `src/ui/UiMode.cpp`, `tests/tst_uimode.cpp`
- Modify: `src/ui/PreferencesDialog.h/.cpp`, `src/ui/ThemeManager.h/.cpp`, `src/ui/MainWindow.h/.cpp`, `src/app/main.cpp`, `tests/tst_preferencesdialog.cpp`, `tests/tst_thememanager.cpp`

**Interfaces:**
- Produces:
  - `enum class InterfaceMode { Automatic, Classic, Touch };`
  - `InterfaceMode loadInterfaceMode(); void saveInterfaceMode(InterfaceMode);` (chave `interface/modo`)
  - `bool loadPenOnly(); void savePenOnly(bool);` (chave `interface/so_caneta`)
  - `bool isAndroid();` (`#ifdef Q_OS_ANDROID`)
  - `bool resolveTouch(InterfaceMode mode, bool android);`
  - `bool touchUi(); void setTouchUi(bool on);` — estado global do processo (diálogos e seletor de cor leem)
  - `struct MainWindowOptions { bool touch = false; bool android = false; static MainWindowOptions fromSettings(); };`
  - `MainWindow(QWidget* parent = nullptr, const MainWindowOptions& options = {});` — guarda as opções (`options()`), chama `setTouchUi(options.touch)`; nesta task ainda não muda o arranjo
  - `ThemeManager(QObject* parent = nullptr, const QString& userDir = defaultUserDir(), EffectsLevel defaultLevel = EffectsLevel::Full);`
  - `PreferencesDialog`: grupo "Interface" com rádios "Automática"/"Clássica"/"Toque" (objectNames `ui-auto`, `ui-classic`, `ui-touch`), nota "Vale ao abrir o ArtLab de novo.", caixa "Desenhar só com a caneta" (`pen-only`); `accept()` grava as duas chaves

- [ ] **Step 1: Testes** — `tst_uimode`: `defaultIsAutomatic`, `saveAndLoadRoundTrip` (cada modo), `resolveTouchTable` (Automatic+android → true; Automatic+desktop → false; Classic+android → false; Touch+desktop → true), `penOnlyDefaultsFalse`. `tst_preferencesdialog`: `interfaceChoicePersists` (marca `ui-touch`, accept → `loadInterfaceMode()==Touch`), `penOnlyPersists`, `noteExplainsRestart` (algum QLabel com o texto exato). `tst_thememanager`: `defaultLevelUsedWithoutSetting` (sem chave salva e `defaultLevel=Reduced` → `effectsLevel()==Reduced`; com chave salva, vale a chave). Todos com organização "ArtLab-teste" e `QSettings().clear()` no `init()`.
- [ ] **Step 2: Rodar** → Expected: falha de compilação.
- [ ] **Step 3: Implementar.** `main.cpp`: `MainWindowOptions::fromSettings()` (= `{resolveTouch(loadInterfaceMode(), isAndroid()), isAndroid()}`) e passa `isAndroid() ? EffectsLevel::Reduced : EffectsLevel::Full` ao `ThemeManager` (a `MainWindow` cria o ThemeManager: recebe o nível padrão por `MainWindowOptions::android`).
- [ ] **Step 4: Rodar** `ctest --preset dev` → Expected: tudo passa.
- [ ] **Step 5: Commit** — `git commit -m "UI: interface mode and touch preferences"`

### Task 4: Gestos de toque no canvas

**Files:**
- Create: `src/ui/TouchGestures.h`, `src/ui/TouchGestures.cpp`, `tests/tst_touchgestures.cpp`
- Modify: `src/core/StrokeSession.h/.cpp`, `src/ui/CanvasView.h/.cpp`, `tests/tst_stroke.cpp`, `tests/tst_canvasview.cpp`

**Interfaces:**
- Produces:
  - `void StrokeSession::cancel();` — devolve a cel ao estado do início, não empilha comando; depois dele `finish()` devolve false
  - `TouchGestures` (puro, sem widgets):
    ```cpp
    struct TouchPoint { int id; QPointF pos; };
    struct GestureAction {
        enum Kind { ToolPress, ToolMove, ToolRelease, ToolCancel, PanZoomBegin, PanZoom, PanZoomEnd, Undo, Redo } kind;
        QPointF pos;          // Tool*: posição do dedo
        QPointF startCenter;  // PanZoom: centro no início do gesto
        QPointF center;       // PanZoom: centro agora
        double scale = 1.0;   // PanZoom: distância atual / distância inicial (1 com um dedo só)
    };
    class TouchGestures {
    public:
        void setPenOnly(bool on);  // um dedo vira arrasto da vista (PanZoom com scale 1)
        QList<GestureAction> begin(const QList<TouchPoint>& points, qint64 ms);
        QList<GestureAction> update(const QList<TouchPoint>& points, qint64 ms);
        QList<GestureAction> end(const QList<TouchPoint>& points, qint64 ms);  // pontos ainda na tela
        QList<GestureAction> cancel();
    };
    ```
    Regras: 1 dedo → ToolPress/Move/Release; chegou o 2º dedo com ação de ferramenta em andamento → ToolCancel e começa PanZoom; 2+ dedos → PanZoom (centro = média, escala = distância média ao centro / inicial); quando todos soltam: se o gesto durou < 250 ms e nenhum dedo andou > 10 px e o máximo de dedos foi 2 → Undo, 3 → Redo (em vez de PanZoomEnd); depois de um gesto de 2+ dedos, os dedos que sobram não desenham até todos soltarem.
  - `void CanvasView::cancelInteraction();` — traço (`StrokeSession::cancel`), forma (`ShapeSession::cancel`), retângulo de seleção (volta a seleção de antes), arrasto do conteúdo solto (volta à posição do início); nada vai para o desfazer
  - `void CanvasView::setPenOnly(bool on);` e sinais `void undoRequested(); void redoRequested(); void zoomGesture(int zoom);` (o último a cada mudança de zoom na pinça)
  - O `CanvasView` aceita toques (`WA_AcceptTouchEvents`), trata `TouchBegin/Update/End/Cancel` em `event()` e aplica: Tool* → `pressAt/moveTo/releaseButton` com botão esquerdo; ToolCancel → `cancelInteraction()`; PanZoom → zoom = `round(zoomInicial × scale)` limitado a 1–64 e deslocamento tal que o pixel sob `startCenter` fique sob `center`.

- [ ] **Step 1: Testes** — `tst_stroke`: `cancelRestoresCelWithoutUndo`. `tst_touchgestures`: `oneFingerDraws` (Press, Move, Release nas posições), `secondFingerCancelsStroke` (… ToolCancel, PanZoomBegin), `pinchScale` (dedos de distância 100 → 200: scale 2, center no meio), `twoFingerTapUndo` (solta em 200 ms, moveu 5 px → Undo e nenhum PanZoomEnd), `slowTwoFingerIsNotUndo` (300 ms → PanZoomEnd), `movedTwoFingerIsNotUndo` (11 px), `threeFingerTapRedo`, `leftoverFingerDoesNotDraw` (após pinça, solta um dedo, mexe o outro → nenhuma ToolMove), `penOnlyFingerPans` (1 dedo → PanZoomBegin/PanZoom com scale 1, nenhuma Tool*). `tst_canvasview` (QTest::touchEvent num `QPointingDevice` de tela): `touchDrawsPixel`, `pinchZoomsAroundMidpoint` (zoom 8 → 16, o pixel que estava sob o meio continua sob o meio), `secondFingerLeavesNoPixelAndNoUndo` (traço cancelado: cel igual à de antes, `undoStack()->count()` igual), `twoFingerTapEmitsUndo` (QSignalSpy), `penOnlyFingerPansWithoutPainting` (com `setPenOnly(true)`: arrastar um dedo muda `view().offset()` e não pinta nenhum pixel).
- [ ] **Step 2: Rodar** `tst_touchgestures`, `tst_canvasview`, `tst_stroke` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `StrokeSession::cancel`, `TouchGestures`, e o toque no `CanvasView`.
- [ ] **Step 4: Rodar** `ctest --preset dev` → Expected: tudo passa.
- [ ] **Step 5: Commit** — `git commit -m "Canvas: touch gestures (draw, pinch, pan, undo/redo taps)"`

### Task 5: TouchShell responsivo

**Files:**
- Create: `src/ui/TouchLayout.h/.cpp`, `src/ui/TouchShell.h/.cpp`, `tests/tst_touchshell.cpp`
- Modify: `src/ui/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `enum class TouchLayout { Portrait, Landscape, Tablet }; TouchLayout chooseTouchLayout(QSize windowSize);` (regras dos Global Constraints)
  - `constexpr int kTouchTarget = 48; constexpr int kTouchSpacing = 8;`
  - ```cpp
    struct TouchShellParts {
        QWidget* canvas;                 // o CanvasView
        QList<QAction*> tools;           // ações das ferramentas, na ordem da barra
        QWidget* palette;                // PalettePanel (+ ColorSwatches num container)
        QList<std::pair<QString, QWidget*>> panels; // "Camadas", "Quadros", "Prévia", "Pincel"
        QAction* menu;                   // abre o menu ☰
        QAction* undo; QAction* redo; QAction* play;
        QAction* swapColors;             // ⇄ ao lado da paleta ("Trocar cores")
        QList<QAction*> context;         // Recortar, Copiar, Colar, Girar, Espelhar ↔, Espelhar ↕, Confirmar, Cancelar
    };
    class TouchShell : public QWidget {
        Q_OBJECT
    public:
        TouchShell(const TouchShellParts& parts, QWidget* parent = nullptr);
        TouchLayout currentLayout() const;
        void setTitle(const QString& title);       // nome do arquivo, com • quando modificado
        void setContextVisible(bool visible);      // barra de contexto
        void openPanel(int index);                 // -1 fecha; Tablet: troca a aba
        int openPanelIndex() const;                // -1 = nenhum
        bool handleBack();                         // fecha o painel aberto; true se fechou algo
        void showZoom(int zoom);                   // "800%" por 1 s sobre o canvas
    };
    ```
  - objectNames para teste: `touch-topbar`, `touch-tools` (QScrollArea), `touch-palette`, `touch-tabs`, `touch-sheet`, `touch-side` (coluna do tablet), `touch-context`, `touch-title`, `touch-zoom`.
  - Em Portrait/Landscape os painéis ficam num `QStackedWidget` dentro de `touch-sheet` (por cima do canvas, ancorado embaixo / à direita, altura ≤ 60% / largura ≤ 50%); em Tablet o mesmo `QStackedWidget` vai para `touch-side` com abas, e `touch-sheet` some. Trocar de arranjo move os widgets sem recriá-los e mantém o painel aberto.

- [ ] **Step 1: Testes** (`tst_touchshell`, com widgets simples no lugar do canvas e dos painéis) — `layoutRules` (360×740 Portrait, 740×360 Landscape, 1280×800 Tablet, 899×700 Portrait, 600×499 Landscape, 599×400 Portrait); `buttonsAreTouchSized` (todo QToolButton da barra de cima, das ferramentas, das abas e do contexto tem altura e largura ≥ 48); `portraitArrangement` (topbar em cima, ferramentas acima das abas, paleta acima das ferramentas); `landscapeArrangement` (ferramentas à esquerda do canvas, paleta à direita); `tabletHasSideColumn` (`touch-side` visível, `touch-sheet` escondido, painéis visíveis sem abrir); `openPanelSheet` (`openPanel(0)` → sheet visível, altura ≤ 0,6 × altura; `handleBack()` → true e fecha; de novo → false); `rotateKeepsOpenPanel` (Portrait com "Quadros" aberto → resize para 740×360 → `openPanelIndex()==1` e o painel visível; → 1280×800 → aba "Quadros" atual); `contextBarToggles`; `smallPhoneToolsScrollAndSheetCapped` (320×568 com 9 ferramentas + 3 extras: a área `touch-tools` rola na horizontal e a última ação fica visível depois de `ensureWidgetVisible`; sheet ≤ 0,6 × 568); `zoomToastShowsAndHides` (`showZoom(8)` → `touch-zoom` com "800%" visível; após 1100 ms escondido).
- [ ] **Step 2: Rodar** `tst_touchshell` → Expected: falha de compilação.
- [ ] **Step 3: Implementar** `TouchLayout` e `TouchShell` (rearranja em `resizeEvent`; estilo pelo tema atual, com `kTouchTarget`).
- [ ] **Step 4: Rodar** `ctest --preset dev` → Expected: tudo passa.
- [ ] **Step 5: Commit** — `git commit -m "UI: responsive touch shell"`

### Task 6: Janela no modo toque (integração, Voltar, ciclo de vida)

**Files:**
- Modify: `src/ui/MainWindow.h/.cpp`, `src/ui/LayersPanel.cpp`, `src/ui/TimelinePanel.cpp`, `src/ui/PalettePanel.cpp`, `src/ui/ToolOptionsPanel.cpp`, `tests/tst_mainwindow.cpp`

**Interfaces:**
- Consumes: `MainWindowOptions` (Task 3), `TouchShell`/`TouchShellParts` (Task 5), sinais `undoRequested/redoRequested/zoomGesture` e `setPenOnly` (Task 4), `loadPenOnly()` (Task 3).
- Produces:
  - Com `options.touch`: sem docks, sem barra de ferramentas, sem barra de status, menu da janela escondido; `centralWidget()` é um `TouchShell` (objectName `touch-shell`) com o canvas, as ações das ferramentas, paleta, painéis "Camadas"/"Quadros"/"Prévia"/"Pincel", e a ação ☰ que abre um `QMenu` com os submenus do menu da janela (itens ≥ 48 px pelo estilo `QMenu::item { min-height: 48px }` aplicado só no modo toque).
  - Ações novas: `Confirmar` (objectName `confirm-floating`, chama `canvas()->commitFloating()`) e `Cancelar` (`cancel-floating`, `cancelFloating()`), habilitadas com conteúdo solto; barra de contexto visível quando há seleção (`Document::selectionChanged` com retângulo não vazio) ou conteúdo solto.
  - `TouchShell::setTitle` recebe `"<nome>•"` quando modificado.
  - `void MainWindow::onApplicationStateChanged(Qt::ApplicationState state);` (ligado a `qApp->applicationStateChanged`): `Suspended`/`Hidden`/`Inactive` → `autosaveNow()`, pausa a reprodução e `themes()->setPaused(true)`; `Active` → `setPaused(false)`.
  - Voltar (`Qt::Key_Back` na janela): com o menu ☰ aberto, fecha o menu; senão `TouchShell::handleBack()`; se não fechou nada → `close()` (que já pergunta sobre alterações).
  - Painéis em modo toque (`touchUi()`): linhas/células e botões com altura ≥ 48.

- [ ] **Step 1: Testes** (`tst_mainwindow`, janela com `MainWindowOptions{true, false}`) — `touchModeHasShellNoDocks` (`findChild<TouchShell*>("touch-shell")`, nenhum `QDockWidget` visível, `menuBar()->isVisible()==false`, `statusBar()` não visível); `classicModeUnchanged` (opções padrão: docks visíveis como hoje); `menuButtonShowsFileMenu` (o menu ☰ contém um submenu com título "Arquivo"); `contextBarFollowsSelection` (selecionar tudo → contexto visível; desmarcar → escondido); `confirmCancelFloating` (colar imagem → `confirm-floating` habilitada; acionar → `hasFloating()==false` e pixels gravados; outro colar + `cancel-floating` → pixels de antes); `twoFingerUndoUndoes` (pintar com toque, `canvas()->undoRequested()` emitido → pixel desfeito); `titleShowsModifiedDot`; `backClosesPanelThenAsksToSave` (abrir painel, Key_Back → fechado; doc modificado, Key_Back → `askSaveChanges` chamado); `backClosesMenu` (menu ☰ aberto, Key_Back → menu fechado e janela aberta); `suspendWritesRecoveryCopy` (doc modificado, `onApplicationStateChanged(Qt::ApplicationSuspended)` → a cópia de recuperação existe — mesmo critério do teste de autosave atual — e `themes()->clockRunning()==false`); `rotateDuringStrokeKeepsStroke` (toque pressionado e movido em 360×740, `resize(740,360)`, mais um move, soltar → um único passo no desfazer e os pixels pintados); `penOnlyAppliedFromSettings` (`savePenOnly(true)` antes de criar a janela → o canvas move a vista com um dedo).
- [ ] **Step 2: Rodar** `tst_mainwindow` → Expected: falham os testes novos.
- [ ] **Step 3: Implementar** a integração na `MainWindow` (o arranjo clássico continua em `createDocks()/createToolBar()/createStatusBar()`; o toque em `createTouchShell()`).
- [ ] **Step 4: Rodar** `ctest --preset dev` → Expected: tudo passa, inclusive os testes antigos da janela clássica.
- [ ] **Step 5: Commit** — `git commit -m "UI: main window in touch mode"`

### Task 7: Cor e diálogos para toque

**Files:**
- Create: `src/ui/TouchColorDialog.h/.cpp`, `src/ui/DialogPresentation.h/.cpp`, `tests/tst_touchcolordialog.cpp`, `tests/tst_dialogpresentation.cpp`
- Modify: `src/ui/ColorSwatches.cpp`, `src/ui/PalettePanel.cpp`, `src/ui/NewSpriteDialog.cpp`, `src/ui/ExportDialog.cpp`, `src/ui/SliceDialog.cpp`, `src/ui/PreferencesDialog.cpp`, `src/ui/MainWindow.cpp`

**Interfaces:**
- Produces:
  - `class TouchColorDialog : public QDialog` com `TouchColorDialog(QRgb initial, const QString& title, QWidget* parent)`, `QRgb color() const`, `void setColor(QRgb)`; partes com objectNames `sv-square`, `hue-bar`, `alpha-bar`, `hex-field`, `old-color`, `new-color`; toque/arrasto no quadrado muda saturação/brilho, na barra muda matiz/alfa; hex aceita `#rrggbb` e `#rrggbbaa`.
  - `std::optional<QRgb> pickColor(QRgb initial, QWidget* parent, const QString& title);` — `touchUi()` ? `TouchColorDialog` : `QColorDialog::getColor(..., ShowAlphaChannel)`; os três pontos que pedem cor passam a usá-la (o gancho `PalettePanel::askColor` padrão também).
  - `enum class DialogStyle { Window, FullScreen }; DialogStyle dialogStyleFor(QSize available, bool touch);` — FullScreen se `touch` e (largura < 900 ou altura < 600).
  - `QWidget* touchDialogBody(QDialog* dialog);` — com `touchUi()`, cria uma `QScrollArea` (objectName `dialog-body`) no layout do diálogo e devolve o widget de dentro para o conteúdo; sem toque devolve o próprio diálogo. Os diálogos Novo sprite, Exportar, Fatiar e Preferências montam o conteúdo nele, com os botões fora da área rolável.
  - `int execDialog(QDialog& dialog);` — aplica `dialogStyleFor(tela disponível, touchUi())` (FullScreen → `showMaximized` antes do `exec`) e instala um filtro que transforma `Qt::Key_Back` em `reject()`. Todos os `exec()` da `MainWindow` passam por ela.

- [ ] **Step 1: Testes** — `tst_touchcolordialog`: `startsWithInitialColor`, `dragOnSquareChangesSaturationValue` (arrastar para o canto superior direito → S e V máximos, matiz igual), `hueBarChangesHue`, `alphaBarChangesAlpha`, `hexFieldAcceptsRgbAndRgba` (`#ff000080` → `qRgba(255,0,0,128)`), `controlsAreTouchSized` (≥ 48 de altura nas barras e botões). `tst_dialogpresentation`: `styleRules` ((360,740,true) FullScreen; (1280,800,true) Window; (360,740,false) Window); `touchBodyScrolls` (com `setTouchUi(true)`, `ExportDialog` tem `QScrollArea` "dialog-body"; sem toque não tem); `backRejectsDialog` (Key_Back num diálogo aberto por `execDialog` → `QDialog::Rejected`); `pickColorUsesTouchDialogInTouchMode` (com `setTouchUi(true)`, `pickColor` abre um `TouchColorDialog` — fechar por timer e conferir pelo `QApplication::activeModalWidget()`).
- [ ] **Step 2: Rodar** → Expected: falha de compilação.
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar** `ctest --preset dev` → Expected: tudo passa (os testes antigos dos diálogos continuam passando sem toque).
- [ ] **Step 5: Commit** — `git commit -m "UI: touch color picker and touch-friendly dialogs"`

### Task 8: Arquivos no Android: exportar em .zip, compartilhar, recentes e licenças

**Files:**
- Create: `src/ui/AndroidShare.h/.cpp`, `src/ui/LicensesDialog.h/.cpp`, `packaging/android/src/io/github/hiagolim11/artlab/ShareHelper.java`, `packaging/android/res/xml/file_paths.xml`, `resources/licenses.qrc` (ou glob nos recursos da UI), `tests/tst_licensesdialog.cpp`
- Modify: `src/ui/MainWindow.h/.cpp`, `src/ui/ExportDialog.h/.cpp`, `src/ui/CMakeLists.txt`, `tests/tst_mainwindow.cpp`, `tests/tst_exportdialog.cpp`

**Interfaces:**
- Consumes: `renderExportFiles`, `zipExportFiles`, `writeFileBytes`, `writeModeFor`, `displayFileName` (Task 2); `MainWindowOptions::android` (Task 3); `execDialog` (Task 7).
- Produces:
  - `ExportDialog::setShareMode(bool on);` — esconde o campo de arquivo e o botão Escolher…, troca o texto do OK para "Compartilhar"; `request().path` fica vazio.
  - Com `options.android`: Exportar usa `renderExportFiles`; um arquivo → grava no caminho escolhido; vários → o seletor sugere `<base>.zip` e grava `zipExportFiles(...)`.
  - Ação Arquivo › "Compartilhar…" (objectName `share`, só com `options.android`): `askExport` em modo compartilhar → gera os arquivos (vários → `<base>.zip`) em `QStandardPaths::CacheLocation + "/share/"` e chama o gancho `std::function<bool(const QString& path, const QString& mime)> shareFile;` (padrão: `shareFileWithAndroid`); em falha `showError`.
  - `bool shareFileWithAndroid(const QString& path, const QString& mime);` — no Android chama `ShareHelper.share(activity, path, mime)` por `QJniObject` (FileProvider com autoridade `io.github.hiagolim11.artlab.share`, `ACTION_SEND`, chooser "Compartilhar"); no desktop devolve false.
  - MIME: `.png` → `image/png`, `.gif` → `image/gif`, `.zip` → `application/zip`.
  - Recentes: abrir um recente que falha com o arquivo inacessível (URI `content:` que não abre, ou caminho que não existe) mostra "Não consegui abrir. Abra de novo por Abrir…" e tira da lista (caminhos de disco mantêm a mensagem atual de "não existe mais").
  - Ajuda › "Licenças…" (`licenses`, em todos os sistemas): `LicensesDialog` com uma lista (TERCEIROS, LGPL-3.0, GPL-3.0, OFL ×3, miniz) e o texto ao lado; textos embutidos como recursos `:/licenses/<arquivo>`. No Android, a última linha do Sobre vira "As licenças completas estão em Ajuda › Licenças…".

- [ ] **Step 1: Testes** — `tst_exportdialog`: `shareModeHidesPath`. `tst_mainwindow` (janela com `android=true`): `androidExportSheetWritesZip` (exportar spritesheet para o caminho que `askSaveFile` devolve, terminado em `.zip` → zip com `x.png` e `x.json`), `androidExportGifWritesSingleFile`, `shareWritesFileAndCallsHook` (gancho recebe um caminho existente dentro da pasta de cache e `image/gif`), `shareZipForSequence` (`application/zip`), `shareHiddenOnDesktop` (sem `android`, a ação `share` não existe ou está invisível), `shareFailureShowsError` (gancho devolve false → `showError` chamado), `recentContentUriFailsWithHint` (recente `content://nada/1` → mensagem exata e sai da lista), `aboutOnAndroidPointsToLicenses`. `tst_licensesdialog`: `listsSevenLicenses`, `selectingShowsText` (escolher LGPL → texto contém "GNU LESSER GENERAL PUBLIC LICENSE").
- [ ] **Step 2: Rodar** → Expected: falham.
- [ ] **Step 3: Implementar** (o Java usa `androidx.core.content.FileProvider.getUriForFile`, `Intent.ACTION_SEND`, `EXTRA_STREAM`, `FLAG_GRANT_READ_URI_PERMISSION`, `Intent.createChooser`).
- [ ] **Step 4: Rodar** `ctest --preset dev` → Expected: tudo passa; e `packaging/android/make-apk.sh build/android dist` → Expected: APK monta (o Java compila no Gradle).
- [ ] **Step 5: Commit** — `git commit -m "Android: zip exports, share, recent files and licenses"`

### Task 9: CI do Android, fumaça no emulador e APK na Release

**Files:**
- Modify: `.github/workflows/package.yml`, `README.md`

**Interfaces:**
- Consumes: `make-apk.sh` (Task 1), `artlab-smoke: ok` (Task 1).

- Job `android` (ubuntu-24.04) no workflow Pacotes, com os mesmos gatilhos e o mesmo `RELEASE_TAG`: checkout (`ref: ${{ inputs.tag }}`); conferência da tag (bash); JDK 17 (`actions/setup-java`); `sdkmanager` com `platforms;android-34`, `build-tools;34.0.0`, `ndk;26.1.10909125`; Qt pelo `aqt` (`linux android 6.8.3 android_arm64_v8a --autodesktop`); `make-apk.sh` com `ANDROID_KEYSTORE_BASE64`/`ANDROID_KEYSTORE_PASSWORD` dos segredos (vazios → chave de depuração); upload do artefato `artlab-Android`.
- Job `android-smoke` (`needs: android`): `reactivecircus/android-emulator-runner@v2` (API 34, `x86_64`, `google_apis`); instala o APK, `am start -n io.github.hiagolim11.artlab/org.qtproject.qt.android.bindings.QtActivity -e applicationArguments --smoke-test`, espera até 60 s por `artlab-smoke: ok` no `logcat`, falha se aparecer `FATAL EXCEPTION` ou `Fatal signal`; `timeout-minutes: 15`. Se a imagem x86_64 não rodar o APK arm64, ruling: montar também um APK x86_64 só para a fumaça.
- `release` passa a `needs: [package, android, android-smoke]`; o upload inclui `dist/*.apk`.
- README: seção "Android" em Baixar e instalar (baixar o APK pelo navegador do celular, permitir instalar apps desconhecidos, Android 9+; atualizar instala por cima se a chave for a mesma).

- [ ] **Step 1: Escrever o workflow e o README**; `actionlint` sem erros.
- [ ] **Step 2: Verificar** — push do branch → Expected: Pacotes verde com Windows, Linux, Android e android-smoke; artefato `ArtLab-0.1.0-android-arm64.apk`; `release` pulado.
- [ ] **Step 3: Commit** — `git commit -m "CI: Android APK, emulator smoke and release upload"`

### Task 10: Chave de assinatura do ArtLab (precisa do dono)

**Files:** nenhum no repositório.

- [ ] **Step 1: Parar e pedir autorização ao dono** para: gerar a chave (`keytool -genkeypair -alias artlab -keyalg RSA -keysize 4096 -validity 36500`, senha aleatória), gravar os segredos `ANDROID_KEYSTORE_BASE64` e `ANDROID_KEYSTORE_PASSWORD` no repositório (API de segredos do GitHub; se a sessão não tiver permissão, o dono cola os dois pelo site em Settings › Secrets and variables › Actions) e entregar a ele a cópia de segurança (arquivo `.keystore` + senha).
- [ ] **Step 2: Verificar** — rodar o workflow Pacotes à mão no `main` → Expected: o log do job `android` não tem "chave de depuração"; `apksigner verify --print-certs` mostra o certificado `CN=ArtLab`.

---

## Fora deste plano

Play Store (AAB, conta de desenvolvedor), "Abrir com ArtLab" pelo gerenciador de arquivos, pressão da caneta, iPhone/iPad.
