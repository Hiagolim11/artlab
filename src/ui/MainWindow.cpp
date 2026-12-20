#include "MainWindow.h"

#include "AnimationStudio.h"
#include "ApiKeyStore.h"
#include "PixelLabClient.h"
#include "PreferencesDialog.h"
#include "ThemeManager.h"
#include "ThemeWidgets.h"

#include "CanvasView.h"
#include "DialogPresentation.h"
#include "ColorSwatches.h"
#include "Document.h"
#include "FileIO.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "LayersPanel.h"
#include "LicensesDialog.h"
#include "NewSprite.h"
#include "NewSpriteDialog.h"
#include "PaletteFiles.h"
#include "PaletteOps.h"
#include "PaletteVariantsDialog.h"
#include "PalettePanel.h"
#include "Playback.h"
#include "PreviewPanel.h"
#include "PxaFormat.h"
#include "RampDialog.h"
#include "Reference.h"
#include "RegionOps.h"
#include "CanvasSizeDialog.h"
#include "SliceDialog.h"
#include "LospecDialog.h"
#include "LospecFetcher.h"
#include "OutlineDialog.h"
#include "ReplaceColorDialog.h"
#include "RotateDialog.h"
#include "ShortcutsDialog.h"
#include "SpriteSizeDialog.h"
#include "SpriteSlicesDialog.h"
#include "Sprite.h"
#include "TilemapDialogs.h"
#include "TilemapOps.h"
#include "TilesetPanel.h"
#include "TimelinePanel.h"
#include "GodotExport.h"
#include "ToolOptionsPanel.h"
#include "TouchShell.h"

#include <QActionGroup>
#include <QButtonGroup>
#include <QBoxLayout>
#include <QClipboard>
#include <QCloseEvent>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUndoStack>

#include <QSet>

#include <functional>
#include <limits>

namespace {
QString fileFilter()
{
    return MainWindow::tr("Projeto ArtLab (*.pxa)");
}

QString pngFilter()
{
    return MainWindow::tr("Imagens PNG (*.png)");
}

// Todos os formatos de imagem que o Qt lê aqui (PNG, JPEG, BMP, GIF…).
QString imageFilter()
{
    QStringList patterns;
    for (const QByteArray& format : QImageReader::supportedImageFormats())
        patterns << QStringLiteral("*.") + QString::fromLatin1(format);
    return MainWindow::tr("Imagens (%1)").arg(patterns.join(QLatin1Char(' ')));
}

const QString kGeometryKey = QStringLiteral("janela/geometria");
const QString kStateKey = QStringLiteral("janela/estado");
const QString kRecentKey = QStringLiteral("arquivos/recentes");
constexpr int kMaxRecentFiles = 10;
constexpr int kAutosaveMs = 2 * 60 * 1000;
constexpr int kStatusMs = 5000;

// Paleta do modo toque: as cores atuais ao lado da grade (faixa larga) ou em cima dela (coluna).
class TouchPaletteBox : public QWidget
{
public:
    TouchPaletteBox(QWidget* swatches, QWidget* palette)
    {
        setObjectName(QStringLiteral("touch-palette-box"));
        layout_ = new QBoxLayout(QBoxLayout::LeftToRight, this);
        layout_->setContentsMargins(0, 0, 0, 0);
        layout_->setSpacing(kTouchSpacing);
        layout_->addWidget(swatches, 0, Qt::AlignCenter);
        layout_->addWidget(palette, 1);
    }

protected:
    void resizeEvent(QResizeEvent* ev) override
    {
        QWidget::resizeEvent(ev);
        layout_->setDirection(width() >= height() ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    }

private:
    QBoxLayout* layout_ = nullptr;
};

// Ícone das ferramentas de tilemap (os pacotes de tema só desenham as outras): grade 2×2 na cor de destaque, com uma
// célula cheia (Pincel de peça) ou uma mancha sobre os cantos das quatro (Pincel de terreno). Desenho em "pixels" de
// 2 px (4 px no @2x), sem suavização, como os ícones do tema.
QIcon tilemapToolIcon(Tool tool, const QColor& accent)
{
    QIcon icon;
    for (int scale : {1, 2}) {
        const int u = 2 * scale;
        QPixmap pixmap(16 * u, 16 * u);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        auto cell = [&](int x, int y, int w, int h, const QColor& c) { p.fillRect(x * u, y * u, w * u, h * u, c); };
        const QColor line = accent.darker(150);
        for (int i : {2, 8, 13}) {
            cell(i, 2, 1, 12, line);
            cell(2, i, 12, 1, line);
        }
        if (tool == Tool::TileBrush) {
            cell(3, 3, 5, 5, accent);
            cell(4, 4, 2, 2, accent.lighter(140));
        } else {
            cell(6, 5, 5, 7, accent);
            cell(5, 6, 7, 5, accent);
            cell(6, 6, 2, 2, accent.lighter(140));
        }
        icon.addPixmap(pixmap);
    }
    return icon;
}

// Painel do modo toque numa área rolável: em tela pequena ele rola em vez de ser cortado.
QScrollArea* scrollable(QWidget* panel)
{
    auto* area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setWidget(panel);
    return area;
}
} // namespace

MainWindow::MainWindow(QWidget* parent, const MainWindowOptions& options)
    : QMainWindow(parent)
    , options_(options)
{
    setTouchUi(options_.touch);
    askSaveChanges = [this](const QString& docName) {
        QMessageBox box(QMessageBox::Warning, tr("ArtLab"), tr("Salvar alterações em \"%1\"?").arg(docName),
                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
        box.setInformativeText(tr("As alterações serão perdidas se você não salvar."));
        box.button(QMessageBox::Save)->setText(tr("Salvar"));
        box.button(QMessageBox::Discard)->setText(tr("Não salvar"));
        box.button(QMessageBox::Cancel)->setText(tr("Cancelar"));
        box.setDefaultButton(QMessageBox::Save);
        return static_cast<QMessageBox::StandardButton>(execDialog(box));
    };
    showError = [this](const QString& message) {
        QMessageBox box(QMessageBox::Warning, tr("ArtLab"), message, QMessageBox::Ok, this);
        execDialog(box);
    };
    askDiscardStudioWork = [this] {
        QMessageBox box(QMessageBox::Warning, tr("Estúdio de Animação"),
                        tr("O Estúdio de Animação tem tomadas que não foram para o projeto ou uma geração em "
                           "andamento. Descartar?"),
                        QMessageBox::NoButton, this);
        QPushButton* discard = box.addButton(tr("Descartar"), QMessageBox::DestructiveRole);
        QPushButton* cancel = box.addButton(tr("Cancelar"), QMessageBox::RejectRole);
        box.setDefaultButton(cancel);
        execDialog(box);
        return box.clickedButton() == discard;
    };
    askSavePath = [this](const QString& suggested) {
        return QFileDialog::getSaveFileName(this, tr("Salvar como"), suggested, fileFilter());
    };
    askOpenPaths = [this](const QString& title, const QString& filter, bool multiple) {
        if (multiple)
            return QFileDialog::getOpenFileNames(this, title, documentFolder(), filter);
        const QString path = QFileDialog::getOpenFileName(this, title, documentFolder(), filter);
        return path.isEmpty() ? QStringList() : QStringList{path};
    };
    askSaveFile = [this](const QString& title, const QString& suggested, const QString& filter) {
        return QFileDialog::getSaveFileName(this, title, suggested, filter);
    };
    askExport = [this](const ExportRequest& initial) -> std::optional<ExportRequest> {
        ExportDialog dialog(doc_->sprite(), initial, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.request();
    };
    askSlice = [this](const QImage& image) -> std::optional<SliceOptions> {
        SliceDialog dialog(image, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.options();
    };
    askCanvasSize = [this](QSize current) -> std::optional<std::pair<QSize, CanvasAnchor>> {
        CanvasSizeDialog dialog(current, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return std::make_pair(dialog.size(), dialog.anchor());
    };
    askSpriteSize = [this](QSize current) -> std::optional<QSize> {
        SpriteSizeDialog dialog(current, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.size();
    };
    askShortcuts = [this](const QList<ShortcutEntry>& entries) -> std::optional<QList<ShortcutEntry>> {
        ShortcutsDialog dialog(entries, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.entries();
    };
    askLospecSlug = [this] {
        LospecDialog dialog(this);
        return execDialog(dialog) == QDialog::Accepted ? dialog.slug() : QString();
    };
    lospec_ = new LospecFetcher(this);
    connect(lospec_, &LospecFetcher::finished, this, [this](const LospecPalette& palette) {
        canvas_->finishInteraction();
        setPaletteColors(*doc_, palette.colors, tr("Importar paleta do Lospec"));
        const QString name = palette.name.isEmpty() ? lospec_->slug() : palette.name;
        const qsizetype n = palette.colors.size();
        statusBar()->showMessage(n == 1 ? tr("Paleta \"%1\" importada (1 cor)").arg(name)
                                        : tr("Paleta \"%1\" importada (%2 cores)").arg(name).arg(n),
                                 kStatusMs);
    });
    connect(lospec_, &LospecFetcher::failed, this, [this](const QString& message) {
        statusBar()->clearMessage();
        showError(message);
    });
    askOutline = [this](QRgb color) -> std::optional<OutlineOptions> {
        OutlineDialog dialog(color, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.options();
    };
    askReplaceColor = [this](QRgb from, QRgb to) -> std::optional<ColorReplaceOptions> {
        ReplaceColorDialog dialog(from, to, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.options();
    };
    askRamp = [this](QRgb base) -> std::optional<RampOptions> {
        RampOptions initial = lastRamp_;
        initial.base = base;
        RampDialog dialog(initial, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        lastRamp_ = dialog.options();
        return lastRamp_;
    };
    askRotate = [this](const QImage& content) -> std::optional<RotateOptions> {
        RotateDialog dialog(content, lastRotate_, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        lastRotate_ = dialog.options();
        return lastRotate_;
    };
    askSpriteSlices = [this](const std::vector<SpriteSlice>& slices,
                             int current) -> std::optional<std::vector<SpriteSlice>> {
        SpriteSlicesDialog dialog(slices, doc_->sprite().size(), current, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.slices();
    };
    askPaletteVariants = [this](const std::vector<PaletteVariant>& variants,
                                int current) -> std::optional<std::vector<PaletteVariant>> {
        PaletteVariantsDialog dialog(variants, doc_->sprite().palette().colors(), current, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.variants();
    };
    askTag = [this](const FrameTag& initial, bool editing) -> std::optional<TagDialogResult> {
        TagDialog dialog(initial, editing, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.result();
    };
    askTilemapLayer = [this](QSize locked) -> std::optional<QSize> {
        NewTilemapLayerDialog dialog(this);
        if (locked.isValid())
            dialog.lockTileSize(locked);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.tileSize();
    };
    askTerrain = [this](int number) -> std::optional<std::pair<QString, QRgb>> {
        NewTerrainDialog dialog(number, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return std::pair<QString, QRgb>(dialog.name(), dialog.color());
    };
    askTileFrames = [this](int current, const QString& title) -> std::optional<int> {
        TileAnimationDialog dialog(current, title, this);
        if (execDialog(dialog) != QDialog::Accepted)
            return std::nullopt;
        return dialog.frameCount();
    };
    askTilesetImage = [this] {
        return QFileDialog::getOpenFileName(this, tr("Importar tileset"), documentFolder(),
                                            tr("Imagens (*.png *.gif *.bmp *.jpg *.jpeg)"));
    };
    askOpenLarge = [this](const QString& fileName) {
        QMessageBox box(QMessageBox::Warning, tr("ArtLab"),
                        tr("O projeto \"%1\" é muito grande e pode usar muita memória. Abrir mesmo assim?").arg(fileName),
                        QMessageBox::Open | QMessageBox::Cancel, this);
        box.button(QMessageBox::Open)->setText(tr("Abrir"));
        box.button(QMessageBox::Cancel)->setText(tr("Cancelar"));
        box.setDefaultButton(QMessageBox::Cancel);
        return execDialog(box) == QMessageBox::Open;
    };
    askRestore = [this](const RecoveryEntry& entry) {
        QMessageBox box(QMessageBox::Question, tr("ArtLab"),
                        tr("O ArtLab não foi fechado corretamente. Restaurar a cópia de \"%1\"?").arg(entry.name),
                        QMessageBox::Yes | QMessageBox::Discard | QMessageBox::Cancel, this);
        box.setInformativeText(entry.savedAt.isValid()
                                   ? tr("Cópia gravada em %1.")
                                         .arg(QLocale().toString(entry.savedAt.toLocalTime(), QLocale::ShortFormat))
                                   : tr("Não foi possível ler a data da cópia."));
        box.button(QMessageBox::Yes)->setText(tr("Restaurar"));
        box.button(QMessageBox::Discard)->setText(tr("Descartar"));
        box.button(QMessageBox::Cancel)->setText(tr("Depois"));
        box.setDefaultButton(QMessageBox::Yes);
        return static_cast<QMessageBox::StandardButton>(execDialog(box));
    };

    execPreferences = [](PreferencesDialog& dialog) { return execDialog(dialog); };
    showAbout = [this](const QString& title, const QString& text) {
        QMessageBox box(QMessageBox::Information, title, text, QMessageBox::Ok, this);
        if (!windowIcon().isNull()) // como QMessageBox::about: o ícone do programa
            box.setIconPixmap(windowIcon().pixmap(64, 64));
        execDialog(box);
    };
    // Tema salvo aplicado antes de criar os widgets; o relógio dos efeitos só anda com a janela à vista.
    themes_ = new ThemeManager(this, ThemeManager::defaultUserDir());
    themes_->setPaused(true);

    canvas_ = new CanvasView(this);
    setCentralWidget(canvas_);
    swatches_ = new ColorSwatches(this);
    canvas_->setColors(swatches_->primary(), swatches_->secondary());
    connect(swatches_, &ColorSwatches::colorsChanged, canvas_, &CanvasView::setColors);
    connect(canvas_, &CanvasView::colorPicked, swatches_, [this](QRgb c, bool primary) {
        primary ? swatches_->setPrimary(c) : swatches_->setSecondary(c);
    });

    createActions();
    createToolBar();
    createDocks();
    createStatusBar();
    createThemeControls();
    createStudio();
    createHelpMenu();
    if (options_.touch)
        createTouchShell();
    buildShortcutRegistry();
    applySavedShortcuts();
    resize(1280, 800);
    setDockNestingEnabled(true);

    recovery_ = std::make_unique<RecoverySession>(RecoverySession::defaultDir());
    autosaveTimer_ = new QTimer(this);
    autosaveTimer_->setObjectName(QStringLiteral("autosaveTimer"));
    autosaveTimer_->setInterval(kAutosaveMs);
    connect(autosaveTimer_, &QTimer::timeout, this, &MainWindow::autosaveNow);
    autosaveTimer_->start();

    // Gestos de toque (dois dedos = Desfazer, três = Refazer) e "Desenhar só com a caneta" valem em todo modo.
    connect(canvas_, &CanvasView::undoRequested, this, &MainWindow::undo);
    connect(canvas_, &CanvasView::redoRequested, this, &MainWindow::redo);
    canvas_->setPenOnly(loadPenOnly());

    setDocument(std::make_unique<Document>(createSprite(NewSpriteOptions{})));
    rebuildRecentMenu();

    // Layout da sessão anterior (docks, barra de ferramentas e janela). O modo toque se arruma sozinho.
    QSettings settings;
    if (!options_.touch && settings.contains(kGeometryKey))
        restoreGeometry(settings.value(kGeometryKey).toByteArray());
    if (!options_.touch && settings.contains(kStateKey))
        restoreState(settings.value(kStateKey).toByteArray());
}

MainWindow::~MainWindow()
{
    // Vista e painéis soltam o documento antes de ele ser destruído.
    canvas_->setDocument(nullptr);
    palettePanel_->setDocument(nullptr);
    layersPanel_->setDocument(nullptr);
    timelinePanel_->setDocument(nullptr);
    previewPanel_->setDocument(nullptr);
    tilesetPanel_->setDocument(nullptr);
    studio_->setDocument(nullptr);
    // Ao ser destruída, a pilha de desfazer avisa "voltou ao salvo": a janela, já pela metade,
    // não pode receber esse aviso.
    releaseDocument(doc_.get());
    doc_.reset();
}

void MainWindow::releaseDocument(Document* doc)
{
    if (!doc)
        return;
    doc->disconnect(this);
    doc->undoStack().disconnect(this);
}

void MainWindow::createActions()
{
    // Atalhos com sequências explícitas, iguais em todo sistema: as StandardKey mudam
    // (no Windows, Redo já é Ctrl+Y — duplicar deixa o atalho ambíguo — e SaveAs não tem atalho).
    QMenu* file = menuBar()->addMenu(tr("Arquivo"));
    QAction* a = file->addAction(tr("Novo…"), this, &MainWindow::onNew);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    a = file->addAction(tr("Abrir…"), this, &MainWindow::onOpen);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_O));
    recentMenu_ = file->addMenu(tr("Abrir recente"));
    recentMenu_->setToolTipsVisible(true);
    connect(recentMenu_, &QMenu::aboutToShow, this, &MainWindow::rebuildRecentMenu); // outra janela pode ter mudado
    a = file->addAction(tr("Salvar"), this, [this] { save(); });
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
    a = file->addAction(tr("Salvar como…"), this, [this] { saveAs(); });
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    file->addSeparator();
    QMenu* importMenu = file->addMenu(tr("Importar"));
    importMenu->addAction(tr("PNG…"), this, &MainWindow::onImportPng);
    importMenu->addAction(tr("Sequência de PNGs…"), this, &MainWindow::onImportSequence);
    importMenu->addAction(tr("Spritesheet…"), this, &MainWindow::onImportSpritesheet);
    a = importMenu->addAction(tr("Imagem de referência…"), this, &MainWindow::onImportReference);
    a->setObjectName(QStringLiteral("reference-image"));
    a->setStatusTip(tr("Mostra uma imagem para desenhar por cima ou do lado; ela não é exportada"));
    a = file->addAction(tr("Exportar…"), this, &MainWindow::onExport);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
    file->addSeparator();
    file->addAction(tr("Importar paleta…"), this, &MainWindow::onImportPalette);
    a = file->addAction(tr("Importar paleta do Lospec…"), this, &MainWindow::onImportLospec);
    a->setObjectName(QStringLiteral("lospec-palette"));
    file->addAction(tr("Exportar paleta…"), this, &MainWindow::onExportPalette);
    file->addSeparator();
    a = file->addAction(tr("Sair"), this, &QWidget::close);
    a->setShortcut(QKeySequence::Quit);

    QMenu* edit = menuBar()->addMenu(tr("Editar"));
    undoAction_ = edit->addAction(tr("Desfazer"), this, &MainWindow::undo);
    undoAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Z));
    redoAction_ = edit->addAction(tr("Refazer"), this, &MainWindow::redo);
    redoAction_->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Y), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)});
    edit->addSeparator();
    a = edit->addAction(tr("Recortar"), this, &MainWindow::cut);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_X));
    a = edit->addAction(tr("Copiar"), this, &MainWindow::copy);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_C));
    a = edit->addAction(tr("Colar"), this, &MainWindow::paste);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_V));
    a = edit->addAction(tr("Apagar"), this, &MainWindow::deleteSelection);
    a->setShortcut(QKeySequence(Qt::Key_Delete));
    edit->addSeparator();
    a = edit->addAction(tr("Selecionar tudo"), this, &MainWindow::selectAll);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_A));
    a = edit->addAction(tr("Desmarcar"), this, &MainWindow::deselect);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    a = edit->addAction(tr("Inverter seleção"), this, &MainWindow::invertSelection);
    a->setObjectName(QStringLiteral("invert-selection"));
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I));
    a = edit->addAction(tr("Novo pincel da seleção"), this, &MainWindow::onBrushFromSelection);
    a->setObjectName(QStringLiteral("brush-from-selection"));
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    a = edit->addAction(tr("Nova slice da seleção"), this, &MainWindow::onSliceFromSelection);
    a->setObjectName(QStringLiteral("slice-from-selection"));
    a->setToolTip(tr("Região com nome para a engine (9-slice e pivô); sem seleção, o sprite inteiro"));
    edit->addSeparator();
    a = edit->addAction(tr("Preferências…"), this, &MainWindow::onPreferences);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    a = edit->addAction(tr("Atalhos de teclado…"), this, &MainWindow::onShortcuts);
    a->setObjectName(QStringLiteral("shortcuts"));
    a->setStatusTip(tr("Troca as teclas de qualquer comando dos menus e das ferramentas"));

    QMenu* image = menuBar()->addMenu(tr("Imagem"));
    a = image->addAction(tr("Espelhar horizontal"), this, [this] { flip(Qt::Horizontal); });
    a->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_H));
    a = image->addAction(tr("Espelhar vertical"), this, [this] { flip(Qt::Vertical); });
    a->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_V));
    image->addSeparator();
    image->addAction(tr("Girar 90° horário"), this, [this] { rotate(true); });
    image->addAction(tr("Girar 90° anti-horário"), this, [this] { rotate(false); });
    a = image->addAction(tr("Girar…"), this, &MainWindow::onRotateAny);
    a->setObjectName(QStringLiteral("rotate-any"));
    a = image->addAction(tr("Contorno…"), this, &MainWindow::onOutline);
    a->setObjectName(QStringLiteral("outline"));
    a->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_O));
    a = image->addAction(tr("Trocar cor…"), this, &MainWindow::onReplaceColor);
    a->setObjectName(QStringLiteral("replace-color"));
    a->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_R));
    a = image->addAction(tr("Gerar rampa de cores…"), this, &MainWindow::onColorRamp);
    a->setObjectName(QStringLiteral("color-ramp"));
    a = image->addAction(tr("Variações de paleta…"), this, &MainWindow::onEditPaletteVariants);
    a->setObjectName(QStringLiteral("palette-variants"));
    a->setToolTip(tr("O mesmo desenho com outras cores (ex.: inimigo vermelho e azul), visto e exportado à parte"));
    paletteLinkedAction_ = image->addAction(tr("Paleta ligada ao desenho"));
    paletteLinkedAction_->setObjectName(QStringLiteral("palette-linked"));
    paletteLinkedAction_->setCheckable(true);
    paletteLinkedAction_->setToolTip(tr("Editar uma cor da paleta troca essa cor em todos os pixels"));
    connect(paletteLinkedAction_, &QAction::triggered, this, [this](bool on) {
        canvas_->finishInteraction();
        setPaletteLinked(*doc_, on);
        syncPaletteVariants(); // sem mudança (ou recusado), a marca volta ao estado do documento
    });
    a = image->addAction(tr("Slices…"), this, &MainWindow::onEditSlices);
    a->setObjectName(QStringLiteral("slices"));
    a->setToolTip(tr("Edita as slices do sprite: nome, retângulo, centro 9-slice e pivô"));
    image->addSeparator();
    a = image->addAction(tr("Tamanho da tela…"), this, &MainWindow::onCanvasSize);
    a->setObjectName(QStringLiteral("canvas-size"));
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C));
    a = image->addAction(tr("Redimensionar sprite…"), this, &MainWindow::onSpriteSize);
    a->setObjectName(QStringLiteral("sprite-size"));
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_I));

    QMenu* frame = menuBar()->addMenu(tr("Quadro"));
    frame->addAction(tr("Novo quadro"), this, [this] { newFrame(false); });
    frame->addAction(tr("Duplicar quadro"), this, [this] { newFrame(true); });
    a = frame->addAction(tr("Duplicar quadro ligado"), this, &MainWindow::newLinkedFrame);
    a->setObjectName(QStringLiteral("linked-frame"));
    a->setToolTip(tr("Novo quadro cujas cels são as mesmas do atual: pintar em um muda os dois"));
    frame->addAction(tr("Apagar quadro"), this, &MainWindow::deleteCurrentFrame);
    frame->addSeparator();
    a = frame->addAction(tr("Ligar cels"), this, [this] { onLinkCels(true); });
    a->setObjectName(QStringLiteral("link-cels"));
    a->setToolTip(tr("Na camada atual, os quadros selecionados passam a usar a imagem do primeiro"));
    a = frame->addAction(tr("Desligar cels"), this, [this] { onLinkCels(false); });
    a->setObjectName(QStringLiteral("unlink-cels"));
    a->setToolTip(tr("Na camada atual, cada quadro selecionado ganha a sua cópia"));
    frame->addSeparator();
    a = frame->addAction(tr("Nova tag…"), this, &MainWindow::newTag);
    a->setObjectName(QStringLiteral("new-tag"));
    a->setToolTip(tr("Cria uma tag de animação nos quadros selecionados"));
    frame->addSeparator();
    a = frame->addAction(tr("Quadro anterior"), this, [this] { stepFrame(-1); });
    a->setShortcut(QKeySequence(Qt::Key_Comma));
    a = frame->addAction(tr("Próximo quadro"), this, [this] { stepFrame(1); });
    a->setShortcut(QKeySequence(Qt::Key_Period));
    // Enter só toca com o foco no canvas, na timeline ou na prévia: num campo de texto, Enter é do campo.
    playAction_ = frame->addAction(tr("Tocar/Pausar"), this, [this] { setPlaying(!player_.isPlaying()); });
    playAction_->setShortcuts({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});
    playAction_->setShortcutContext(Qt::WidgetShortcut);
    canvas_->addAction(playAction_);
    frame->addSeparator();
    onionAction_ = frame->addAction(tr("Onion skin"));
    onionAction_->setCheckable(true);
    connect(onionAction_, &QAction::triggered, this, [this](bool on) {
        OnionSettings o = doc_->sprite().onion();
        o.enabled = on;
        doc_->setOnion(o);
    });

    QMenu* tilemap = menuBar()->addMenu(tr("Tilemap"));
    a = tilemap->addAction(tr("Nova camada de tilemap…"), this, &MainWindow::onNewTilemapLayer);
    a->setObjectName(QStringLiteral("tilemap-new-layer"));
    a->setToolTip(tr("Camada de peças: pintar numa célula muda a peça em todo o mapa"));
    tilemap->addSeparator();
    newTerrainAction_ = tilemap->addAction(tr("Novo terreno…"), this, &MainWindow::onNewTerrain);
    newTerrainAction_->setObjectName(QStringLiteral("tilemap-new-terrain"));
    newTerrainAction_->setToolTip(tr("Cria as 15 peças guia do autotile por cantos e carimba o molde 4×4 no mapa"));
    a = tilemap->addAction(tr("Importar tileset…"), this, &MainWindow::onImportTileset);
    a->setObjectName(QStringLiteral("tilemap-import"));
    a->setToolTip(tr("Fatia uma imagem em peças do tamanho do tileset"));

    viewMenu_ = menuBar()->addMenu(tr("Ver"));
    a = viewMenu_->addAction(tr("Ajustar à janela"), canvas_, &CanvasView::zoomToFit);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    a = viewMenu_->addAction(tr("100%"), canvas_, &CanvasView::zoomTo100);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_1));
    viewMenu_->addSeparator();
    QAction* grid = viewMenu_->addAction(tr("Grade de pixel"));
    grid->setCheckable(true);
    grid->setChecked(canvas_->gridVisible());
    connect(grid, &QAction::toggled, canvas_, &CanvasView::setGridVisible);

    QMenu* custom = viewMenu_->addMenu(tr("Grade personalizada"));
    auto* gridGroup = new QActionGroup(this);
    gridGroup->setExclusive(true);
    for (int cell : {0, 8, 16, 32, 64}) {
        QAction* g = custom->addAction(cell == 0 ? tr("Desligada") : tr("%1×%1").arg(cell));
        g->setCheckable(true);
        g->setChecked(cell == canvas_->customGrid());
        gridGroup->addAction(g);
        connect(g, &QAction::triggered, canvas_, [this, cell] { canvas_->setCustomGrid(cell); });
    }
    a = viewMenu_->addAction(tr("Modo ladrilho"));
    a->setObjectName(QStringLiteral("tile-mode"));
    a->setCheckable(true);
    a->setChecked(canvas_->isTiled());
    a->setToolTip(tr("Repete o quadro 3×3 e deixa os traços atravessarem as bordas"));
    connect(a, &QAction::toggled, canvas_, &CanvasView::setTiled);
    showSlicesAction_ = viewMenu_->addAction(tr("Slices"));
    showSlicesAction_->setObjectName(QStringLiteral("show-slices"));
    showSlicesAction_->setCheckable(true);
    showSlicesAction_->setChecked(canvas_->slicesVisible());
    showSlicesAction_->setToolTip(tr("Mostra o contorno, o centro 9-slice e o pivô de cada slice"));
    connect(showSlicesAction_, &QAction::toggled, canvas_, &CanvasView::setSlicesVisible);
    variantMenu_ = viewMenu_->addMenu(tr("Variação de paleta"));
    variantMenu_->setObjectName(QStringLiteral("variant-menu"));
    variantMenu_->menuAction()->setToolTip(tr("Mostra uma variação de paleta no canvas e na Prévia"));
    variantGroup_ = new QActionGroup(this);
    variantGroup_->setExclusive(true);
    originalVariantAction_ = variantMenu_->addAction(tr("Original"));
    originalVariantAction_->setCheckable(true);
    originalVariantAction_->setChecked(true);
    variantGroup_->addAction(originalVariantAction_);
    connect(originalVariantAction_, &QAction::triggered, this, [this] { showPaletteVariant(-1); });

    swapAction_ = new QAction(tr("Trocar cores"), this);
    swapAction_->setShortcut(QKeySequence(Qt::Key_X));
    connect(swapAction_, &QAction::triggered, swatches_, &ColorSwatches::swap);
    addAction(swapAction_);
}

void MainWindow::createToolBar()
{
    QToolBar* tools = new QToolBar(tr("Ferramentas"), this);
    toolsBar_ = tools;
    tools->setObjectName(QStringLiteral("toolsToolBar"));
    tools->setToolButtonStyle(Qt::ToolButtonIconOnly);
    tools->setIconSize(QSize(32, 32));
    if (options_.touch)
        tools->hide(); // a TouchShell mostra as ferramentas
    else
        addToolBar(Qt::LeftToolBarArea, tools);

    toolGroup_ = new QActionGroup(this);
    toolGroup_->setExclusive(true);
    struct ToolDef
    {
        Tool tool;
        QString name;
        QKeySequence key;
        QString tipName; // a dica é "tipName (atalho) — tipExtra"
        QString tipExtra;
    };
    const ToolDef defs[] = {
        {Tool::Pencil, tr("Lápis"), QKeySequence(Qt::Key_B), tr("Lápis"), {}},
        {Tool::Eraser, tr("Borracha"), QKeySequence(Qt::Key_E), tr("Borracha"), {}},
        {Tool::Bucket, tr("Balde"), QKeySequence(Qt::Key_G), tr("Balde de tinta"), {}},
        {Tool::Gradient, tr("Degradê"), QKeySequence(Qt::SHIFT | Qt::Key_G), tr("Degradê"),
         tr("arraste da cor primária à secundária; preenche como o Balde, Shift trava o ângulo")},
        {Tool::Line, tr("Linha"), QKeySequence(Qt::Key_L), tr("Linha"), tr("Shift trava o ângulo")},
        {Tool::Rectangle, tr("Retângulo"), QKeySequence(Qt::Key_U), tr("Retângulo"), tr("Shift = quadrado")},
        {Tool::Ellipse, tr("Elipse"), QKeySequence(Qt::SHIFT | Qt::Key_U), tr("Elipse"), tr("Shift = círculo")},
        {Tool::Select, tr("Seleção"), QKeySequence(Qt::Key_M), tr("Seleção retangular"), tr("Shift soma, Alt tira")},
        {Tool::MagicWand, tr("Varinha mágica"), QKeySequence(Qt::Key_W), tr("Varinha mágica"), tr("Shift soma, Alt tira")},
        {Tool::Lasso, tr("Laço"), QKeySequence(Qt::Key_Q), tr("Laço"), tr("Shift soma, Alt tira")},
        {Tool::Move, tr("Mover"), QKeySequence(Qt::Key_V), tr("Mover"), tr("Enter confirma, Esc cancela")},
        {Tool::Eyedropper, tr("Conta-gotas"), QKeySequence(Qt::Key_I), tr("Conta-gotas"),
         tr("ou Alt nas ferramentas de desenho")},
        {Tool::TileBrush, tr("Pincel de peça"), QKeySequence(), tr("Pincel de peça"),
         tr("só em camada de tilemap; botão direito esvazia")},
        {Tool::TerrainBrush, tr("Pincel de terreno"), QKeySequence(), tr("Pincel de terreno"),
         tr("só em camada de tilemap; botão direito apaga o terreno")},
    };
    for (const ToolDef& d : defs) {
        QAction* a = tools->addAction(d.name);
        a->setShortcut(d.key);
        toolTips_.insert(a, {d.tipName, d.tipExtra});
        a->setCheckable(true);
        a->setChecked(d.tool == canvas_->tool());
        toolGroup_->addAction(a);
        const Tool t = d.tool;
        connect(a, &QAction::triggered, canvas_, [this, t] { canvas_->setTool(t); });
        toolActions_.append({d.tool, a});
    }
    refreshToolTips();
    connect(canvas_, &CanvasView::toolChanged, this, [this](Tool t) {
        for (const auto& [tool, action] : std::as_const(toolActions_))
            if (tool == t)
                action->setChecked(true);
        updateToolPulse();
    });
    // Brilho pulsante sobre a ferramenta ativa.
    toolPulse_ = new PulseOverlay(tools);
    updateToolPulse();
    tools->addSeparator();
    if (options_.touch)
        addActions(toolGroup_->actions()); // com a barra escondida, os atalhos (B, E, G…) vêm da janela
    else
        tools->addWidget(swatches_);
}

QDockWidget* MainWindow::addPanel(QWidget* panel, const QString& title, const char* objectName,
                                  Qt::DockWidgetArea area)
{
    auto* dock = new QDockWidget(title, this);
    dock->setObjectName(QLatin1String(objectName));
    dock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable
                      | QDockWidget::DockWidgetFloatable);
    dock->setWidget(panel);
    // Painel com a moldura do tema (regra QWidget[artlabPanel="true"] do style.qss) e título temático.
    panel->setProperty("artlabPanel", true);
    panel->setAttribute(Qt::WA_StyledBackground, true);
    titleBars_ << new DockTitleBar(dock);
    addDockWidget(area, dock);
    return dock;
}

void MainWindow::createDocks()
{
    palettePanel_ = new PalettePanel(this);
    layersPanel_ = new LayersPanel(this);
    toolOptionsPanel_ = new ToolOptionsPanel(this);
    timelinePanel_ = new TimelinePanel(this);
    previewPanel_ = new PreviewPanel(this);
    tilesetPanel_ = new TilesetPanel(this);
    if (options_.touch) {
        // A TouchShell posiciona os painéis (createTouchShell); a moldura do tema vale igual.
        for (QWidget* panel : std::initializer_list<QWidget*>{palettePanel_, layersPanel_, toolOptionsPanel_,
                                                              timelinePanel_, previewPanel_, tilesetPanel_}) {
            panel->setProperty("artlabPanel", true);
            panel->setAttribute(Qt::WA_StyledBackground, true);
        }
    } else {
        QDockWidget* palette = addPanel(palettePanel_, tr("Paleta"), "paletteDock");
        QDockWidget* layers = addPanel(layersPanel_, tr("Camadas"), "layersDock");
        QDockWidget* options = addPanel(toolOptionsPanel_, tr("Pincel"), "toolOptionsDock");
        QDockWidget* timeline = addPanel(timelinePanel_, tr("Quadros"), "timelineDock", Qt::BottomDockWidgetArea);
        QDockWidget* preview = addPanel(previewPanel_, tr("Prévia"), "previewDock", Qt::BottomDockWidgetArea);
        splitDockWidget(timeline, preview, Qt::Horizontal);
        // Tileset numa aba atrás de Camadas: aparece na frente ao criar uma camada de tilemap.
        tilesetDock_ = addPanel(tilesetPanel_, tr("Tileset"), "tilesetDock");
        tabifyDockWidget(layers, tilesetDock_);
        layers->raise();

        QMenu* panels = viewMenu_->addMenu(tr("Painéis"));
        for (QDockWidget* d : {palette, layers, tilesetDock_, options, timeline, preview})
            panels->addAction(d->toggleViewAction());
    }

    for (const char* name : {"timelineGrid", "previewView"}) {
        QWidget* w = findChild<QWidget*>(QLatin1String(name));
        Q_ASSERT(w);
        w->addAction(playAction_);
    }
    connect(timelinePanel_, &TimelinePanel::currentFrameChanged, this, [this](int f) {
        canvas_->setCurrentFrame(f);
        if (f != player_.frame()) // o aviso do próprio player não recomeça a contagem
            player_.setFrame(f);
        updateFrameLabel();
    });
    connect(timelinePanel_, &TimelinePanel::currentLayerChanged, layersPanel_, &LayersPanel::setCurrentLayer);
    connect(layersPanel_, &LayersPanel::currentLayerChanged, timelinePanel_, &TimelinePanel::setCurrentLayer);
    connect(timelinePanel_, &TimelinePanel::playToggled, this, &MainWindow::setPlaying);
    connect(timelinePanel_, &TimelinePanel::tagClicked, this, &MainWindow::editTag);
    connect(&player_, &AnimationPlayer::playingChanged, timelinePanel_, &TimelinePanel::setPlaying);
    connect(&player_, &AnimationPlayer::frameChanged, timelinePanel_, [this](int f) {
        if (f != timelinePanel_->currentFrame()) // o eco do próprio clique não desfaz a seleção de quadros
            timelinePanel_->setCurrentFrame(f);
    });
    connect(canvas_, &CanvasView::interactionStarted, &player_, &AnimationPlayer::pause);

    palettePanel_->setCurrentColor(swatches_->primary());
    connect(swatches_, &ColorSwatches::colorsChanged, palettePanel_,
            [this](QRgb primary, QRgb) { palettePanel_->setCurrentColor(primary); });
    connect(palettePanel_, &PalettePanel::rampRequested, this, &MainWindow::onColorRamp);
    connect(palettePanel_, &PalettePanel::colorClicked, swatches_, [this](QRgb c, bool primary) {
        primary ? swatches_->setPrimary(c) : swatches_->setSecondary(c);
    });
    connect(layersPanel_, &LayersPanel::currentLayerChanged, canvas_, &CanvasView::setCurrentLayer);
    connect(layersPanel_, &LayersPanel::currentLayerChanged, tilesetPanel_, &TilesetPanel::setCurrentLayer);
    connect(tilesetPanel_, &TilesetPanel::tileChosen, canvas_, &CanvasView::setCurrentTile);
    connect(tilesetPanel_, &TilesetPanel::terrainChosen, canvas_, &CanvasView::setCurrentTerrain);
    connect(tilesetPanel_, &TilesetPanel::importRequested, this, &MainWindow::onImportTileset);
    connect(tilesetPanel_, &TilesetPanel::terrainRequested, this, &MainWindow::onNewTerrain);
    connect(tilesetPanel_, &TilesetPanel::tileFromSelectionRequested, this, &MainWindow::onTileFromSelection);
    connect(tilesetPanel_, &TilesetPanel::animateTileRequested, this, &MainWindow::onAnimateTile);
    connect(tilesetPanel_, &TilesetPanel::animateTerrainRequested, this, &MainWindow::onAnimateTerrain);
    connect(timelinePanel_, &TimelinePanel::currentFrameChanged, tilesetPanel_, &TilesetPanel::setCurrentFrame);
    connect(canvas_, &CanvasView::tilemapToolRefused, this, [this] {
        statusBar()->showMessage(tr("O Pincel de peça e o Pincel de terreno só funcionam numa camada de tilemap."),
                                 kStatusMs);
    });
    connect(toolOptionsPanel_, &ToolOptionsPanel::optionsChanged, canvas_, &CanvasView::setToolOptions);
    connect(canvas_, &CanvasView::floatingChanged, this, &MainWindow::updateUndoActions);
    canvas_->setToolOptions(toolOptionsPanel_->options());
}

void MainWindow::createThemeControls()
{
    // Ver › Tema e Ver › Efeitos.
    viewMenu_->addSeparator();
    QMenu* themeMenu = viewMenu_->addMenu(tr("Tema"));
    themeGroup_ = new QActionGroup(this);
    themeGroup_->setExclusive(true);
    for (const Theme* t : themes_->themes()) {
        QAction* a = themeMenu->addAction(t->name);
        a->setObjectName(QStringLiteral("theme-") + t->id);
        a->setToolTip(t->description);
        a->setCheckable(true);
        themeGroup_->addAction(a);
        const QString id = t->id;
        connect(a, &QAction::triggered, themes_, [this, id] { themes_->setTheme(id); });
    }
    QMenu* effectsMenu = viewMenu_->addMenu(tr("Efeitos"));
    effectsGroup_ = new QActionGroup(this);
    effectsGroup_->setExclusive(true);
    const std::pair<EffectsLevel, QString> levels[] = {{EffectsLevel::Full, tr("Completos")},
                                                       {EffectsLevel::Reduced, tr("Reduzidos")},
                                                       {EffectsLevel::Off, tr("Desligados")}};
    for (const auto& [level, text] : levels) {
        QAction* a = effectsMenu->addAction(text);
        a->setObjectName(QStringLiteral("effects-") + effectsLevelKey(level));
        a->setCheckable(true);
        effectsGroup_->addAction(a);
        const EffectsLevel l = level;
        connect(a, &QAction::triggered, themes_, [this, l] { themes_->setEffectsLevel(l); });
    }

    // Logo à esquerda e botão "Tema: …" à direita da barra de menus.
    logo_ = new LogoWidget(menuBar());
    menuBar()->setCornerWidget(logo_, Qt::TopLeftCorner);
    themeButton_ = new QToolButton(menuBar());
    themeButton_->setObjectName(QStringLiteral("themeButton"));
    themeButton_->setToolButtonStyle(Qt::ToolButtonTextOnly);
    themeButton_->setPopupMode(QToolButton::InstantPopup);
    themeButton_->setAutoRaise(true);
    auto* buttonMenu = new QMenu(themeButton_);
    buttonMenu->addActions(themeGroup_->actions());
    themeButton_->setMenu(buttonMenu);

    // Desenhar | Animar, à esquerda do botão de tema (o mesmo que Janela › Estúdio de Animação).
    menuCorner_ = new QWidget(menuBar());
    menuCorner_->setObjectName(QStringLiteral("menu-corner"));
    auto* cornerLayout = new QHBoxLayout(menuCorner_);
    cornerLayout->setContentsMargins(0, 0, 0, 0);
    cornerLayout->setSpacing(2);
    auto* modes = new QButtonGroup(menuCorner_);
    auto modeButton = [&](const char* name, const QString& text, const QString& tip) {
        auto* b = new QToolButton(menuCorner_);
        b->setObjectName(QLatin1String(name));
        b->setText(text);
        b->setToolTip(tip);
        b->setCheckable(true);
        b->setAutoRaise(true);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        modes->addButton(b);
        cornerLayout->addWidget(b);
        return b;
    };
    drawModeButton_ = modeButton("mode-draw", tr("Desenhar"), tr("Editor de pixels (canvas, camadas e quadros)"));
    animateModeButton_ = modeButton("mode-animate", tr("Animar"), tr("Estúdio de Animação (F6)"));
    drawModeButton_->setChecked(true);
    connect(drawModeButton_, &QToolButton::clicked, this, [this] { setStudioMode(false); });
    connect(animateModeButton_, &QToolButton::clicked, this, [this] { setStudioMode(true); });
    cornerLayout->addSpacing(8);
    cornerLayout->addWidget(themeButton_);
    menuBar()->setCornerWidget(menuCorner_, Qt::TopRightCorner);

    connect(themes_, &ThemeManager::themeChanged, this, &MainWindow::applyTheme);
    connect(themes_, &ThemeManager::effectsLevelChanged, this, &MainWindow::applyEffectsLevel);
    connect(themes_, &ThemeManager::tick, this, [this](double seconds) {
        canvas_->advanceEffects(seconds);
        const qreal pulse = pulseIntensity(seconds, themes_->effectsLevel());
        toolPulse_->setIntensity(pulse);
        timelinePanel_->setPulse(pulse);
    });
    applyTheme(themes_->current());
    applyEffectsLevel(themes_->effectsLevel());
}

void MainWindow::createStudio()
{
    keys_ = new ApiKeyStore(options_.memoryKeyStore ? ApiKeyStore::memoryBackend() : ApiKeyStore::systemBackend(),
                            this);
    pixelLab_ = new PixelLabClient(this);
    studio_ = new AnimationStudio(keys_, pixelLab_, this);
    studio_->hide();
    connect(studio_, &AnimationStudio::keyRequested, this, [this] { openPreferences(true); });
    connect(studio_, &AnimationStudio::framesAdded, this, [this](int first) {
        timelinePanel_->setCurrentFrame(first);
        for (const FrameTag& tag : doc_->sprite().tags()) {
            if (tag.from != first)
                continue;
            const int count = tag.to - tag.from + 1;
            statusBar()->showMessage(count == 1 ? tr("Animação '%1' adicionada (1 quadro).").arg(tag.name)
                                                : tr("Animação '%1' adicionada (%2 quadros).").arg(tag.name).arg(count),
                                     kStatusMs);
            break;
        }
    });
    connect(layersPanel_, &LayersPanel::currentLayerChanged, studio_, &AnimationStudio::setCurrentLayer);

    QMenu* window = menuBar()->addMenu(tr("Janela"));
    studioAction_ = window->addAction(tr("Estúdio de Animação"));
    studioAction_->setObjectName(QStringLiteral("studio-action"));
    studioAction_->setCheckable(true);
    studioAction_->setShortcut(QKeySequence(Qt::Key_F6));
    connect(studioAction_, &QAction::triggered, this, &MainWindow::setStudioMode);
    keys_->load();
}

void MainWindow::setStudioMode(bool on)
{
    if (on == studioMode_) {
        syncStudioControls();
        return;
    }
    if (on) {
        canvas_->finishInteraction();
        setPlaying(false);
        drawState_ = saveState();
        for (QDockWidget* dock : findChildren<QDockWidget*>(Qt::FindDirectChildrenOnly))
            dock->hide();
        for (QToolBar* bar : findChildren<QToolBar*>(Qt::FindDirectChildrenOnly))
            bar->hide();
        drawCentral_ = takeCentralWidget(); // takeCentralWidget solta o widget: ele continua da janela
        drawCentral_->setParent(this);
        drawCentral_->hide();
        setCentralWidget(studio_);
        studio_->show();
        if (options_.touch)
            menuBar()->show(); // a TouchShell (com o ☰) sai junto com o canvas
        studio_->setFocus();
    } else {
        QWidget* studio = takeCentralWidget();
        studio->setParent(this);
        studio->hide();
        setCentralWidget(drawCentral_);
        drawCentral_->show();
        drawCentral_ = nullptr;
        restoreState(drawState_);
        if (options_.touch)
            menuBar()->hide();
        canvas_->setFocus();
    }
    studioMode_ = on;
    syncStudioControls();
}

void MainWindow::syncStudioControls()
{
    {
        const QSignalBlocker block(studioAction_);
        studioAction_->setChecked(studioMode_);
    }
    (studioMode_ ? animateModeButton_ : drawModeButton_)->setChecked(true);
}

void MainWindow::createHelpMenu()
{
    QMenu* help = menuBar()->addMenu(tr("Ajuda"));
    help->addAction(tr("Sobre o ArtLab…"), this, [this] {
        const QStringList lines{
            tr("ArtLab %1").arg(QStringLiteral(ARTLAB_VERSION)),
            tr("Editor de pixel art e animação."),
            QString(),
            tr("Feito com Qt %1 (LGPLv3).").arg(QLatin1String(qVersion())),
            tr("Fontes Pixelify Sans, Jacquard 24 e Jacquarda Bastarda 9 (SIL Open Font License 1.1)."),
            tr("Compressão: miniz (MIT)."),
            tr("As licenças completas acompanham o programa, na pasta licenses."),
        };
        showAbout(tr("Sobre o ArtLab"), lines.join(QLatin1Char('\n')));
    });
    QAction* licenses = help->addAction(tr("Licenças…"), this, [this] {
        LicensesDialog dialog(this);
        execDialog(dialog);
    });
    licenses->setObjectName(QStringLiteral("licenses"));
}

void MainWindow::applyTheme(const Theme& theme)
{
    canvas_->setTheme(theme);
    for (DockTitleBar* bar : std::as_const(titleBars_))
        bar->setTheme(theme);
    logo_->setTheme(theme);
    themeButton_->setText(tr("Tema: %1").arg(theme.name));
    // A QMenuBar só refaz a geometria dos cantos ao (re)definir o widget: o nome novo pode ser mais largo.
    menuBar()->setCornerWidget(menuCorner_, Qt::TopRightCorner);
    toolPulse_->setColor(theme.color(QStringLiteral("accent")));
    const QStringList& keys = toolIconKeys();
    for (const auto& [tool, action] : std::as_const(toolActions_)) {
        const QString key = keys.value(static_cast<int>(tool));
        if (key.isEmpty()) { // ferramenta sem desenho no pacote do tema
            action->setIcon(tilemapToolIcon(tool, theme.color(QStringLiteral("accent"))));
            continue;
        }
        QIcon icon;
        icon.addFile(theme.path(QStringLiteral("icons/%1.png").arg(key)));
        icon.addFile(theme.path(QStringLiteral("icons/%1@2x.png").arg(key)));
        action->setIcon(icon);
    }
    for (QAction* a : themeGroup_->actions())
        a->setChecked(a->objectName() == QStringLiteral("theme-") + theme.id);
}

void MainWindow::applyEffectsLevel(EffectsLevel level)
{
    canvas_->setEffectsLevel(level);
    for (QAction* a : effectsGroup_->actions())
        a->setChecked(a->objectName() == QStringLiteral("effects-") + effectsLevelKey(level));
    if (level == EffectsLevel::Off) { // brilho fixo, sem pulsar
        toolPulse_->setIntensity(1.0);
        timelinePanel_->setPulse(1.0);
    }
}

void MainWindow::updateToolPulse()
{
    if (!toolPulse_)
        return;
    for (const auto& [tool, action] : std::as_const(toolActions_))
        if (tool == canvas_->tool())
            toolPulse_->setTarget(toolsBar_->widgetForAction(action));
}

void MainWindow::refreshToolTips()
{
    for (auto it = toolTips_.cbegin(); it != toolTips_.cend(); ++it) {
        const QKeySequence key = it.key()->shortcut();
        QString tip = it.value().first;
        if (!key.isEmpty())
            tip += QStringLiteral(" (%1)").arg(key.toString(QKeySequence::NativeText));
        if (!it.value().second.isEmpty())
            tip += QStringLiteral(" — ") + it.value().second;
        it.key()->setToolTip(tip);
    }
}

void MainWindow::buildShortcutRegistry()
{
    // Identificador = caminho no menu, montado uma vez (textos como "Desfazer Pintar" mudam depois).
    shortcutActions_.clear();
    QSet<QAction*> seen;
    QSet<QString> ids;
    auto add = [&](const QString& id, QAction* action) {
        if (!action || seen.contains(action))
            return;
        QString unique = id;
        for (int n = 2; ids.contains(unique); ++n)
            unique = QStringLiteral("%1 (%2)").arg(id).arg(n);
        seen.insert(action);
        ids.insert(unique);
        shortcutActions_.append({unique, action, action->shortcuts()});
    };
    const QString sep = QStringLiteral(" › ");
    for (const auto& [tool, action] : std::as_const(toolActions_))
        add(tr("Ferramentas") + sep + action->text(), action);
    std::function<void(QMenu*, const QString&)> walk = [&](QMenu* menu, const QString& path) {
        if (menu == recentMenu_)
            return; // a lista de recentes muda o tempo todo
        for (QAction* a : menu->actions()) {
            if (a->isSeparator())
                continue;
            const QString name = path + sep + QString(a->text()).remove(QLatin1Char('&'));
            if (a->menu())
                walk(a->menu(), name);
            else
                add(name, a);
        }
    };
    for (QAction* top : menuBar()->actions())
        if (top->menu())
            walk(top->menu(), QString(top->text()).remove(QLatin1Char('&')));
    add(tr("Cores") + sep + swapAction_->text(), swapAction_);
}

void MainWindow::applySavedShortcuts()
{
    const auto saved = loadShortcutOverrides();
    for (const ShortcutAction& s : std::as_const(shortcutActions_))
        if (saved.contains(s.id))
            s.action->setShortcuts(saved.value(s.id));
    refreshToolTips();
}

void MainWindow::onShortcuts()
{
    QList<ShortcutEntry> entries;
    for (const ShortcutAction& s : std::as_const(shortcutActions_))
        entries.append({s.id, s.defaults, s.action->shortcuts()});
    const auto edited = askShortcuts(entries);
    if (!edited)
        return;
    QHash<QString, QList<QKeySequence>> byId;
    for (const ShortcutEntry& e : *edited)
        byId.insert(e.id, e.current);
    QList<ShortcutEntry> result;
    for (const ShortcutAction& s : std::as_const(shortcutActions_)) {
        const QList<QKeySequence> keys = byId.value(s.id, s.action->shortcuts());
        s.action->setShortcuts(keys);
        result.append({s.id, s.defaults, keys});
    }
    saveShortcutOverrides(result);
    refreshToolTips();
    statusBar()->showMessage(tr("Atalhos aplicados."), kStatusMs);
}

void MainWindow::onPreferences()
{
    openPreferences(false);
}

// aiTab: abre já na aba IA (botão "Chave…" do Estúdio).
void MainWindow::openPreferences(bool aiTab)
{
    PreferencesDialog dialog(themes_, this);
    dialog.setAiServices(keys_, pixelLab_);
    if (aiTab)
        dialog.showAiTab();
    if (execPreferences(dialog) == QDialog::Accepted)
        canvas_->setPenOnly(loadPenOnly());
}

void MainWindow::changeEvent(QEvent* ev)
{
    QMainWindow::changeEvent(ev);
    if (ev->type() == QEvent::WindowStateChange && themes_)
        themes_->setPaused(isMinimized() || !isVisible());
}

void MainWindow::showEvent(QShowEvent* ev)
{
    QMainWindow::showEvent(ev);
    themes_->setPaused(isMinimized());
}

void MainWindow::hideEvent(QHideEvent* ev)
{
    QMainWindow::hideEvent(ev);
    themes_->setPaused(true);
}

void MainWindow::createStatusBar()
{
    sizeLabel_ = new QLabel(this);
    sizeLabel_->setObjectName(QStringLiteral("sizeLabel"));
    zoomLabel_ = new QLabel(this);
    zoomLabel_->setObjectName(QStringLiteral("zoomLabel"));
    positionLabel_ = new QLabel(this);
    positionLabel_->setObjectName(QStringLiteral("positionLabel"));
    positionLabel_->setMinimumWidth(110);
    statusBar()->addWidget(positionLabel_);
    frameLabel_ = new QLabel(this);
    frameLabel_->setObjectName(QStringLiteral("frameLabel"));
    frameLabel_->setMinimumWidth(frameLabel_->fontMetrics().horizontalAdvance(tr("Quadro %1/%2").arg(9999).arg(9999)));
    statusBar()->addPermanentWidget(frameLabel_);
    statusBar()->addPermanentWidget(sizeLabel_);
    statusBar()->addPermanentWidget(zoomLabel_);
    if (options_.touch)
        statusBar()->hide(); // o zoom aparece sobre o canvas (TouchShell::showZoom)

    connect(canvas_, &CanvasView::zoomChanged, this, &MainWindow::updateZoomLabel);
    connect(canvas_, &CanvasView::hoverPixelChanged, this, [this](QPoint pixel, bool inside) {
        positionLabel_->setText(inside ? tr("x %1, y %2").arg(pixel.x()).arg(pixel.y()) : QString());
    });
}

void MainWindow::setDocument(std::unique_ptr<Document> doc)
{
    if (!doc)
        return;
    canvas_->finishInteraction();
    player_.pause();
    if (recovery_)
        recovery_->clear(); // a cópia era do documento que sai
    ++changeSerial_;
    if (lospec_ && lospec_->isBusy()) { // a paleta pedida era para o documento que sai
        lospec_->abort();
        statusBar()->clearMessage();
    }
    std::unique_ptr<Document> old = std::move(doc_);
    releaseDocument(old.get()); // o que sai não mexe mais no título nem na recuperação
    doc_ = std::move(doc);
    canvas_->setDocument(doc_.get());
    palettePanel_->setDocument(doc_.get());
    layersPanel_->setDocument(doc_.get());
    timelinePanel_->setDocument(doc_.get());
    previewPanel_->setDocument(doc_.get());
    tilesetPanel_->setDocument(doc_.get());
    tilesetPanel_->setCurrentLayer(layersPanel_->currentLayer());
    tilesetPanel_->setCurrentFrame(timelinePanel_->currentFrame());
    studio_->setDocument(doc_.get()); // tomadas e geração do documento que sai são descartadas
    studio_->setCurrentLayer(layersPanel_->currentLayer());
    player_.setDurations(frameDurations(doc_->sprite()));
    player_.setFrame(0);
    connect(doc_.get(), &Document::framesChanged, this, [this] {
        player_.setDurations(frameDurations(doc_->sprite()));
        updateFrameLabel();
    });
    connect(doc_.get(), &Document::onionChanged, this, &MainWindow::syncOnionAction);
    connect(doc_.get(), &Document::layersChanged, this, &MainWindow::syncPaletteVariants);
    connect(doc_.get(), &Document::layersChanged, this, &MainWindow::syncTilemapActions);
    connect(doc_.get(), &Document::tilePixelsDiscarded, this, [this] {
        statusBar()->showMessage(tr("Pinte sobre uma peça: células vazias do tilemap não guardam pixels."), kStatusMs);
    });
    connect(doc_.get(), &Document::sizeChanged, this, [this] {
        updateSizeLabel();
        toolOptionsPanel_->setSpriteSize(doc_->sprite().size());
    });
    syncOnionAction();
    viewedVariant_ = -1; // documento novo começa nas cores originais
    viewedVariantName_.clear();
    syncPaletteVariants();
    syncTilemapActions();
    updateFrameLabel();
    toolOptionsPanel_->setSpriteSize(doc_->sprite().size());
    QUndoStack* stack = &doc_->undoStack();
    connect(stack, &QUndoStack::indexChanged, this, &MainWindow::updateUndoActions);
    connect(stack, &QUndoStack::canUndoChanged, this, &MainWindow::updateUndoActions);
    connect(stack, &QUndoStack::canRedoChanged, this, &MainWindow::updateUndoActions);
    connect(stack, &QUndoStack::undoTextChanged, this, &MainWindow::updateUndoActions);
    connect(stack, &QUndoStack::redoTextChanged, this, &MainWindow::updateUndoActions);
    connect(stack, &QUndoStack::indexChanged, this, [this] { ++changeSerial_; });
    updateUndoActions();
    connect(doc_.get(), &Document::modifiedChanged, this, &QWidget::setWindowModified);
    connect(doc_.get(), &Document::modifiedChanged, this, [this](bool modified) {
        if (!modified && recovery_)
            recovery_->clear(); // de volta ao estado salvo: nada a recuperar
    });
    connect(doc_.get(), &Document::filePathChanged, this, &MainWindow::updateTitle);
    connect(doc_.get(), &Document::modifiedChanged, this, &MainWindow::updateTitle);
    connect(doc_.get(), &Document::selectionChanged, this, &MainWindow::updateContextBar);
    updateContextBar();
    updateTitle();
    updateSizeLabel();
    updateZoomLabel(canvas_->view().zoom());
    positionLabel_->clear();
    // `old` é destruído aqui, depois que a vista e as ações já o soltaram.
}

void MainWindow::updateFrameLabel()
{
    if (doc_)
        frameLabel_->setText(tr("Quadro %1/%2").arg(timelinePanel_->currentFrame() + 1).arg(doc_->sprite().frameCount()));
}

void MainWindow::syncOnionAction()
{
    const QSignalBlocker block(onionAction_);
    onionAction_->setChecked(doc_ && doc_->sprite().onion().enabled);
}

void MainWindow::setPlaying(bool play)
{
    if (play == player_.isPlaying()) {
        timelinePanel_->setPlaying(play);
        return;
    }
    if (!play) {
        player_.pause();
        return;
    }
    canvas_->finishInteraction();
    player_.setDurations(frameDurations(doc_->sprite()));
    player_.setFrame(timelinePanel_->currentFrame());
    player_.play();
}

void MainWindow::stepFrame(int delta)
{
    const int count = doc_->sprite().frameCount();
    timelinePanel_->setCurrentFrame(((timelinePanel_->currentFrame() + delta) % count + count) % count);
}

void MainWindow::newFrame(bool duplicate)
{
    const int f = addFrame(*doc_, timelinePanel_->currentFrame(), duplicate);
    if (f >= 0)
        timelinePanel_->setCurrentFrame(f);
}

void MainWindow::newLinkedFrame()
{
    canvas_->finishInteraction();
    const int f = addLinkedFrame(*doc_, timelinePanel_->currentFrame());
    if (f >= 0)
        timelinePanel_->setCurrentFrame(f);
}

void MainWindow::onLinkCels(bool link)
{
    canvas_->finishInteraction();
    const int layer = canvas_->currentLayer();
    const QList<int> frames = timelinePanel_->selectedFrames();
    if (frames.isEmpty())
        return;
    if (link && frames.size() < 2) {
        statusBar()->showMessage(tr("Selecione dois ou mais quadros na timeline."), kStatusMs);
        return;
    }
    if (!doc_->sprite().isEditable(layer, frames.first())) {
        statusBar()->showMessage(tr("Esta camada não pode ser editada (oculta, travada ou de referência)."), kStatusMs);
        return;
    }
    if (link ? linkCels(*doc_, layer, frames) : unlinkCels(*doc_, layer, frames))
        return;
    statusBar()->showMessage(link ? tr("Essas cels já estão ligadas.") : tr("Essas cels não estão ligadas."),
                             kStatusMs);
}

void MainWindow::deleteCurrentFrame()
{
    deleteFrame(*doc_, timelinePanel_->currentFrame()); // a timeline limita o quadro atual
}

void MainWindow::updateUndoActions()
{
    if (!doc_)
        return;
    const QUndoStack& stack = doc_->undoStack();
    const bool floating = canvas_->hasFloating();
    auto label = [](const QString& verb, const QString& what) {
        return what.isEmpty() ? verb : verb + QLatin1Char(' ') + what;
    };
    // Com conteúdo solto, Desfazer cancela o solto (não o último passo).
    undoAction_->setText(floating ? tr("Desfazer") : label(tr("Desfazer"), stack.undoText()));
    undoAction_->setEnabled(floating || stack.canUndo());
    redoAction_->setText(label(tr("Refazer"), stack.redoText()));
    redoAction_->setEnabled(stack.canRedo());
}

void MainWindow::undo()
{
    if (canvas_->hasFloating()) {
        canvas_->cancelFloating();
        return;
    }
    canvas_->finishInteraction();
    doc_->undoStack().undo();
}

void MainWindow::redo()
{
    canvas_->finishInteraction();
    doc_->undoStack().redo();
}

void MainWindow::cut()
{
    canvas_->finishInteraction();
    QImage copied;
    cutSelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame(), &copied);
    if (!copied.isNull())
        QGuiApplication::clipboard()->setImage(copied);
}

void MainWindow::copy()
{
    canvas_->finishInteraction();
    QGuiApplication::clipboard()->setImage(copySelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame()));
}

void MainWindow::paste()
{
    const QImage image = QGuiApplication::clipboard()->image();
    if (!image.isNull())
        canvas_->pasteImage(image);
}

void MainWindow::deleteSelection()
{
    canvas_->finishInteraction();
    ::deleteSelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame());
}

void MainWindow::selectAll()
{
    canvas_->finishInteraction();
    doc_->setSelection(QRect(QPoint(0, 0), doc_->sprite().size()));
}

void MainWindow::deselect()
{
    canvas_->finishInteraction();
    doc_->setSelection(QRect());
}

void MainWindow::invertSelection()
{
    canvas_->finishInteraction();
    const QRect all(QPoint(0, 0), doc_->sprite().size());
    const QRegion current = doc_->selection();
    doc_->setSelection(current.isEmpty() ? QRegion(all) : QRegion(all).subtracted(current));
}

void MainWindow::flip(Qt::Orientation orientation)
{
    canvas_->finishInteraction();
    flipSelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame(), orientation);
}

void MainWindow::rotate(bool clockwise)
{
    canvas_->finishInteraction();
    rotateSelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame(), clockwise);
}

void MainWindow::onOutline()
{
    canvas_->finishInteraction();
    if (const auto o = askOutline(swatches_->primary()))
        outlineSelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame(), *o);
}

void MainWindow::onReplaceColor()
{
    canvas_->finishInteraction();
    const auto o = askReplaceColor(swatches_->primary(), swatches_->secondary());
    if (!o)
        return;
    const int n = replaceColor(*doc_, canvas_->currentLayer(), canvas_->currentFrame(), *o);
    statusBar()->showMessage(n == 0   ? tr("Nenhum pixel com essa cor.")
                             : n == 1 ? tr("1 pixel trocado")
                                      : tr("%1 pixels trocados").arg(n),
                             kStatusMs);
}

void MainWindow::onBrushFromSelection()
{
    canvas_->finishInteraction();
    if (doc_->selection().isEmpty()) {
        statusBar()->showMessage(tr("Selecione a área do pincel primeiro."), kStatusMs);
        return;
    }
    QString error;
    const QImage image =
        customBrushImage(copySelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame()), &error);
    if (image.isNull()) {
        statusBar()->showMessage(error, kStatusMs);
        return;
    }
    ToolOptions o = toolOptionsPanel_->options();
    o.brush.shape = BrushShape::Custom;
    o.brush.image = image;
    toolOptionsPanel_->setOptions(o);
    canvas_->setToolOptions(toolOptionsPanel_->options());
    canvas_->setTool(Tool::Pencil);
    statusBar()->showMessage(tr("Pincel personalizado: %1×%2 px").arg(image.width()).arg(image.height()), kStatusMs);
}

// ---- Tilemap ----

void MainWindow::onNewTilemapLayer()
{
    canvas_->finishInteraction();
    const Tileset& tileset = doc_->sprite().tileset();
    const std::optional<QSize> size = askTilemapLayer(tileset.tiles.empty() ? QSize() : tileset.tileSize);
    if (!size)
        return;
    const int layer = addTilemapLayer(*doc_, canvas_->currentLayer(), *size);
    if (layer < 0) {
        statusBar()->showMessage(tr("Não foi possível criar a camada de tilemap."), kStatusMs);
        return;
    }
    layersPanel_->setCurrentLayer(layer);
    showTilesetPanel();
}

void MainWindow::onNewTerrain()
{
    canvas_->finishInteraction();
    const Tileset& tileset = doc_->sprite().tileset();
    if (!tileset.hasTileSize()) {
        statusBar()->showMessage(tr("Crie uma camada de tilemap primeiro."), kStatusMs);
        return;
    }
    const std::optional<std::pair<QString, QRgb>> answer = askTerrain(int(tileset.terrains.size()) + 1);
    if (!answer)
        return;
    bool stamped = false;
    const int terrain = addTerrain(*doc_, canvas_->currentLayer(), answer->first, answer->second, &stamped);
    if (terrain < 0) {
        statusBar()->showMessage(tr("Não foi possível criar o terreno: o limite é de %1 terrenos e %2 peças.")
                                     .arg(kMaxTerrains)
                                     .arg(kMaxTiles),
                                 kStatusMs);
        return;
    }
    const QString name = doc_->sprite().tileset().terrains[size_t(terrain)].name;
    statusBar()->showMessage(stamped ? tr("Terreno \"%1\": molde 4×4 carimbado no mapa.").arg(name)
                                     : tr("Terreno \"%1\" criado sem o molde: precisa de um espaço 4×4 vazio numa "
                                          "camada de tilemap.")
                                           .arg(name),
                             kStatusMs);
    showTilesetPanel();
}

// Sem tileset ainda, pergunta o tamanho da peça e cria também a camada de tilemap (onde as peças vão ser usadas).
void MainWindow::onImportTileset()
{
    canvas_->finishInteraction();
    const QString path = askTilesetImage();
    if (path.isEmpty())
        return;
    QImageReader reader(path);
    const QImage sheet = reader.read();
    if (sheet.isNull()) {
        showError(tr("Não foi possível abrir \"%1\": %2").arg(QFileInfo(path).fileName(), reader.errorString()));
        return;
    }
    if (!doc_->sprite().tileset().hasTileSize()) {
        const std::optional<QSize> size = askTilemapLayer(QSize());
        if (!size)
            return;
        const int layer = addTilemapLayer(*doc_, canvas_->currentLayer(), *size);
        if (layer < 0)
            return;
        layersPanel_->setCurrentLayer(layer);
    }
    const int count = importTiles(*doc_, sheet);
    if (count == 0)
        statusBar()->showMessage(tr("Nenhuma peça importada: a imagem é transparente, menor que uma peça ou o "
                                    "tileset já tem %1 peças.")
                                     .arg(kMaxTiles),
                                 kStatusMs);
    else
        statusBar()->showMessage(count == 1 ? tr("Tileset importado: 1 peça.")
                                            : tr("Tileset importado: %1 peças.").arg(count),
                                 kStatusMs);
    showTilesetPanel();
}

// Peça nova com o canto de cima à esquerda da seleção, na camada e no quadro atuais.
void MainWindow::onTileFromSelection()
{
    canvas_->finishInteraction();
    if (doc_->selection().isEmpty()) {
        statusBar()->showMessage(tr("Selecione a área da peça primeiro."), kStatusMs);
        return;
    }
    const QImage image = copySelection(*doc_, canvas_->currentLayer(), canvas_->currentFrame());
    if (addTile(*doc_, image) < 0)
        statusBar()->showMessage(tr("Não foi possível criar a peça: o limite é de %1 peças.").arg(kMaxTiles),
                                 kStatusMs);
}

void MainWindow::onAnimateTile(int tile)
{
    canvas_->finishInteraction();
    const Tileset& ts = doc_->sprite().tileset();
    if (tile < 0 || tile >= int(ts.tiles.size()))
        return;
    const std::optional<int> count = askTileFrames(tileFrameCount(ts, tile), tr("Animar peça"));
    if (count && setTileFrameCount(*doc_, tile, *count))
        statusBar()->showMessage(tr("Peça animada com %1 quadros.").arg(tileFrameCount(doc_->sprite().tileset(), tile)),
                                 kStatusMs);
}

void MainWindow::onAnimateTerrain(int terrain)
{
    canvas_->finishInteraction();
    const Tileset& ts = doc_->sprite().tileset();
    if (terrain < 0 || terrain >= int(ts.terrains.size()))
        return;
    // Contagem atual: a maior entre as peças do terreno.
    int current = 1;
    for (int mask = 1; mask < 16; ++mask)
        current = std::max(current, tileFrameCount(ts, ts.terrains[size_t(terrain)].tiles[size_t(mask)]));
    const std::optional<int> count = askTileFrames(current, tr("Animar terreno"));
    if (!count || !setTerrainFrameCount(*doc_, terrain, *count))
        return;
    const Tileset& after = doc_->sprite().tileset();
    statusBar()->showMessage(tr("Terreno \"%1\" animado com %2 quadros.")
                                 .arg(after.terrains[size_t(terrain)].name)
                                 .arg(std::clamp(*count, 1, kMaxTileFrames)),
                             kStatusMs);
}

void MainWindow::syncTilemapActions()
{
    newTerrainAction_->setEnabled(doc_ && doc_->sprite().tileset().hasTileSize());
}

void MainWindow::showTilesetPanel()
{
    if (!tilesetDock_) // modo toque: a TouchShell mostra o painel na aba dele
        return;
    tilesetDock_->show();
    tilesetDock_->raise();
}

void MainWindow::onSliceFromSelection()
{
    canvas_->finishInteraction();
    const Sprite& sprite = doc_->sprite();
    std::vector<SpriteSlice> slices = sprite.slices();
    if (int(slices.size()) >= kMaxSlices) {
        statusBar()->showMessage(tr("Limite de %1 slices.").arg(kMaxSlices), kStatusMs);
        return;
    }
    const QRect whole(QPoint(0, 0), sprite.size());
    const QRect area = doc_->selection().boundingRect().intersected(whole);
    SpriteSlice slice;
    slice.name = tr("Slice %1").arg(slices.size() + 1);
    slice.color = defaultSliceColor(int(slices.size()));
    slice.bounds = area.isEmpty() ? whole : area;
    slices.push_back(slice);
    const auto result = askSpriteSlices(slices, int(slices.size()) - 1);
    if (result && setSlices(*doc_, *result, tr("Nova slice")))
        showSlicesAction_->setChecked(true);
}

void MainWindow::onEditSlices()
{
    canvas_->finishInteraction();
    const std::vector<SpriteSlice>& slices = doc_->sprite().slices();
    if (const auto result = askSpriteSlices(slices, slices.empty() ? -1 : 0))
        setSlices(*doc_, *result, tr("Editar slices"));
}

void MainWindow::onEditPaletteVariants()
{
    canvas_->finishInteraction();
    const std::vector<PaletteVariant> variants = doc_->sprite().paletteVariants();
    const int current = viewedVariant_ >= 0 ? viewedVariant_ : (variants.empty() ? -1 : 0);
    const auto result = askPaletteVariants(variants, current);
    if (!result || !setPaletteVariants(*doc_, *result, tr("Variações de paleta")))
        return;
    if (viewedVariant_ < 0 && !doc_->sprite().paletteVariants().empty())
        statusBar()->showMessage(tr("Para ver uma variação no canvas, use Ver › Variação de paleta."), kStatusMs);
}

void MainWindow::syncPaletteVariants()
{
    if (!doc_ || !variantMenu_)
        return;
    const Sprite& sprite = doc_->sprite();
    {
        const QSignalBlocker blocker(paletteLinkedAction_);
        paletteLinkedAction_->setChecked(sprite.paletteLinked());
    }
    QStringList names;
    for (const PaletteVariant& v : sprite.paletteVariants())
        names.append(v.name);
    // A variação vista é seguida pelo nome; um nome trocado (mesma quantidade) mantém a posição; se sumiu, Original.
    int viewed = -1;
    if (viewedVariant_ >= 0) {
        viewed = int(names.indexOf(viewedVariantName_));
        if (viewed < 0 && viewedVariant_ < names.size() && names.size() == variantNames_.size())
            viewed = viewedVariant_;
    }
    if (names != variantNames_) {
        qDeleteAll(variantActions_);
        variantActions_.clear();
        for (int i = 0; i < names.size(); ++i) {
            QAction* a = variantMenu_->addAction(QString(names[i]).replace(QLatin1Char('&'), QStringLiteral("&&")));
            a->setCheckable(true);
            variantGroup_->addAction(a);
            connect(a, &QAction::triggered, this, [this, i] { showPaletteVariant(i); });
            variantActions_.append(a);
        }
        variantNames_ = names;
    }
    setViewedVariant(viewed);
}

void MainWindow::setViewedVariant(int index)
{
    if (index < 0 || index >= variantNames_.size())
        index = -1;
    viewedVariant_ = index;
    viewedVariantName_ = index >= 0 ? variantNames_[index] : QString();
    canvas_->setPaletteVariant(index);
    if (previewPanel_)
        previewPanel_->setPaletteVariant(index);
    if (QAction* a = index >= 0 ? variantActions_.value(index) : originalVariantAction_)
        a->setChecked(true);
}

void MainWindow::showPaletteVariant(int index)
{
    setViewedVariant(index);
    if (viewedVariant_ >= 0)
        statusBar()->showMessage(tr("Vendo a variação \"%1\". A pintura usa as cores reais.").arg(viewedVariantName_),
                                 kStatusMs);
}

void MainWindow::onRotateAny()
{
    canvas_->finishInteraction();
    const int layer = canvas_->currentLayer();
    const int frame = canvas_->currentFrame();
    if (!doc_->sprite().isEditable(layer, frame)) {
        statusBar()->showMessage(tr("Esta camada não pode ser editada (oculta, travada ou de referência)."), kStatusMs);
        return;
    }
    if (doc_->sprite().cel(layer, frame).isNull()) {
        statusBar()->showMessage(tr("Nada para girar nesta cel."), kStatusMs);
        return;
    }
    const auto o = askRotate(copySelection(*doc_, layer, frame));
    if (o)
        rotateSelectionBy(*doc_, layer, frame, o->degrees, o->method);
}

void MainWindow::onColorRamp()
{
    canvas_->finishInteraction();
    const auto o = askRamp(swatches_->primary());
    if (!o)
        return;
    // Quantas cores da rampa faltam na paleta: se entrarem menos, a paleta encheu.
    const QList<QRgb> ramp = colorRamp(*o);
    QList<QRgb> fresh;
    for (QRgb c : ramp)
        if (!doc_->sprite().palette().colors().contains(c) && !fresh.contains(c))
            fresh.append(c);
    const int n = addPaletteColors(*doc_, ramp, tr("Adicionar rampa"));
    QString message;
    if (fresh.isEmpty())
        message = tr("As cores já estão na paleta.");
    else if (n == 0)
        message = tr("A paleta está cheia (%1 cores).").arg(kMaxPaletteColors);
    else {
        message = n == 1 ? tr("1 cor adicionada à paleta") : tr("%1 cores adicionadas à paleta").arg(n);
        if (n < fresh.size())
            message += tr("; ela chegou a %1 cores.").arg(kMaxPaletteColors);
    }
    statusBar()->showMessage(message, kStatusMs);
}

void MainWindow::updateTitle()
{
    setWindowTitle(tr("%1[*] — ArtLab").arg(doc_->displayName()));
    setWindowModified(doc_->isModified());
    if (shell_)
        shell_->setTitle(doc_->isModified() ? doc_->displayName() + QStringLiteral("•") : doc_->displayName());
}

void MainWindow::onCanvasSize()
{
    canvas_->finishInteraction();
    const auto answer = askCanvasSize(doc_->sprite().size());
    QString error;
    if (answer && !resizeCanvas(*doc_, answer->first, answer->second, &error) && !error.isEmpty())
        showError(error);
}

void MainWindow::onSpriteSize()
{
    canvas_->finishInteraction();
    const std::optional<QSize> size = askSpriteSize(doc_->sprite().size());
    QString error;
    if (size && !scaleSprite(*doc_, *size, &error) && !error.isEmpty())
        showError(error);
}

void MainWindow::newTag()
{
    const QList<int> frames = timelinePanel_->selectedFrames();
    if (frames.isEmpty())
        return;
    const int count = int(doc_->sprite().tags().size());
    FrameTag initial;
    initial.name = tr("Tag %1").arg(count + 1);
    initial.from = frames.first();
    initial.to = frames.last();
    initial.color = defaultTagColor(count);
    const auto answer = askTag(initial, false);
    QString error;
    if (answer && addTag(*doc_, answer->tag, &error) < 0 && !error.isEmpty())
        showError(error);
}

void MainWindow::editTag(int index)
{
    const auto& tags = doc_->sprite().tags();
    if (index < 0 || index >= int(tags.size()))
        return;
    const FrameTag current = tags[size_t(index)]; // cópia: o diálogo é modal, mas o vetor pode mudar
    const auto answer = askTag(current, true);
    if (!answer)
        return;
    if (answer->remove) {
        removeTag(*doc_, index);
        return;
    }
    QString error;
    if (!setTag(*doc_, index, answer->tag, &error) && !error.isEmpty())
        showError(error);
}

void MainWindow::updateSizeLabel()
{
    sizeLabel_->setText(tr("%1×%2 px").arg(doc_->sprite().width()).arg(doc_->sprite().height()));
}

void MainWindow::updateZoomLabel(int zoom)
{
    zoomLabel_->setText(tr("Zoom %1%").arg(zoom * 100));
}

bool MainWindow::maybeSave()
{
    if (studio_->hasPendingWork() && !askDiscardStudioWork())
        return false;
    if (!doc_ || !doc_->isModified())
        return true;
    switch (askSaveChanges(doc_->displayName())) {
    case QMessageBox::Save:
        return save();
    case QMessageBox::Discard:
        return true;
    default:
        return false;
    }
}

bool MainWindow::save()
{
    if (doc_->filePath().isEmpty())
        return saveAs();
    return saveTo(doc_->filePath());
}

bool MainWindow::saveAs()
{
    const QString suggested = doc_->filePath().isEmpty()
                                  ? QDir::home().filePath(doc_->displayName() + QStringLiteral(".pxa"))
                                  : doc_->filePath();
    QString path = askSavePath(suggested);
    if (path.isEmpty())
        return false;
    if (!path.endsWith(QStringLiteral(".pxa"), Qt::CaseInsensitive))
        path += QStringLiteral(".pxa");
    return saveTo(path);
}

bool MainWindow::saveTo(const QString& path)
{
    canvas_->finishInteraction();
    QString error;
    if (!savePxa(doc_->sprite(), path, &error)) {
        showError(error);
        return false;
    }
    doc_->setFilePath(path);
    doc_->markSaved();
    recovery_->clear();
    updateTitle();
    addRecentFile(path);
    return true;
}

bool MainWindow::openFile(const QString& path)
{
    canvas_->finishInteraction();
    if (!maybeSave())
        return false;
    QString error;
    bool declined = false;
    std::unique_ptr<Sprite> sprite = loadProject(path, QFileInfo(path).fileName(), &error, &declined);
    if (!sprite) {
        if (!declined)
            showError(error);
        return false;
    }
    auto doc = std::make_unique<Document>(std::move(sprite));
    doc->setFilePath(path);
    setDocument(std::move(doc));
    addRecentFile(path);
    return true;
}

// Abre um .pxa; acima do limite de pixels pergunta antes de abrir sem limite. Recusar não é erro.
std::unique_ptr<Sprite> MainWindow::loadProject(const QString& path, const QString& name, QString* error, bool* declined)
{
    *declined = false;
    bool tooLarge = false;
    std::unique_ptr<Sprite> sprite = loadPxa(path, error, Sprite::kMaxProjectPixels, &tooLarge);
    if (sprite || !tooLarge)
        return sprite;
    if (!askOpenLarge(name)) {
        *declined = true;
        return nullptr;
    }
    return loadPxa(path, error, std::numeric_limits<qint64>::max());
}

bool MainWindow::newSprite(const NewSpriteOptions& o)
{
    canvas_->finishInteraction();
    if (!maybeSave())
        return false;
    std::unique_ptr<Sprite> sprite = createSprite(o);
    if (!sprite) {
        showError(tr("Tamanho inválido: use de 1 a %1 px.").arg(Sprite::kMaxSize));
        return false;
    }
    setDocument(std::make_unique<Document>(std::move(sprite)));
    return true;
}

void MainWindow::onNew()
{
    NewSpriteDialog dialog(this);
    if (execDialog(dialog) == QDialog::Accepted)
        newSprite(dialog.options());
}

void MainWindow::onOpen()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Abrir"), documentFolder(), fileFilter());
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::closeEvent(QCloseEvent* ev)
{
    canvas_->finishInteraction();
    if (!maybeSave()) {
        ev->ignore();
        return;
    }
    if (!options_.touch) {
        QSettings settings;
        settings.setValue(kGeometryKey, saveGeometry());
        settings.setValue(kStateKey, studioMode_ ? drawState_ : saveState()); // docks como no modo Desenhar
    }
    recovery_->clear();
    ev->accept();
}

QString MainWindow::documentFolder() const
{
    return doc_ && !doc_->filePath().isEmpty() ? QFileInfo(doc_->filePath()).absolutePath() : QDir::homePath();
}

QString MainWindow::documentBaseName() const
{
    return doc_ && !doc_->filePath().isEmpty() ? QFileInfo(doc_->filePath()).completeBaseName() : tr("Sem título");
}

// ---- Importar ----

void MainWindow::onImportPng()
{
    canvas_->finishInteraction();
    const QStringList paths = askOpenPaths(tr("Importar PNG"), pngFilter(), false);
    if (paths.isEmpty())
        return;
    QString error;
    adoptImported(::importPng(paths.first(), &error), error);
}

void MainWindow::onImportSequence()
{
    canvas_->finishInteraction();
    const QStringList paths = askOpenPaths(tr("Importar sequência de PNGs"), pngFilter(), true);
    if (paths.isEmpty())
        return;
    QString error;
    adoptImported(::importPngSequence(paths, &error), error);
}

void MainWindow::onImportSpritesheet()
{
    canvas_->finishInteraction();
    const QStringList paths = askOpenPaths(tr("Importar spritesheet"), pngFilter(), false);
    if (paths.isEmpty())
        return;
    QString error;
    const QImage image = loadImportImage(paths.first(), &error);
    if (image.isNull()) {
        showError(error);
        return;
    }
    const std::optional<SliceOptions> options = askSlice(image);
    if (!options)
        return;
    adoptImported(::importSpritesheet(paths.first(), *options, &error), error);
}

// Camada de referência no fundo; a camada atual continua a mesma (o índice dela sobe um).
void MainWindow::onImportReference()
{
    canvas_->finishInteraction();
    const QStringList paths = askOpenPaths(tr("Imagem de referência"), imageFilter(), false);
    if (paths.isEmpty())
        return;
    QString error;
    const QImage image = loadReferenceImage(paths.first(), &error);
    if (image.isNull()) {
        showError(error);
        return;
    }
    const int current = layersPanel_->currentLayer();
    const QString name = QFileInfo(paths.first()).completeBaseName();
    if (addReferenceLayer(*doc_, image, name) < 0) {
        showError(tr("O sprite já tem o máximo de %1 camadas.").arg(Sprite::kMaxLayers));
        return;
    }
    layersPanel_->setCurrentLayer(current + 1);
    statusBar()->showMessage(tr("Referência adicionada: %1").arg(name), kStatusMs);
}

// O importado vira um documento novo sem arquivo, marcado como não salvo. Em erro, o atual fica.
void MainWindow::adoptImported(std::unique_ptr<Sprite> sprite, const QString& error)
{
    if (!sprite) {
        showError(error);
        return;
    }
    if (!maybeSave())
        return;
    auto doc = std::make_unique<Document>(std::move(sprite));
    doc->markUnsaved();
    setDocument(std::move(doc));
}

// ---- Exportar ----

// Parte do último pedido da sessão (tipo, escala, camadas, folha, tag); o intervalo volta a ser
// o sprite todo e o nome segue o documento, na pasta da última exportação.
ExportRequest MainWindow::initialExportRequest() const
{
    ExportRequest initial = lastExport_.value_or(ExportRequest{});
    initial.options.firstFrame = 0;
    initial.options.lastFrame = -1;
    const QString folder = lastExport_ && !lastExport_->path.isEmpty() ? QFileInfo(lastExport_->path).absolutePath()
                                                                        : documentFolder();
    if (initial.kind == ExportKind::GodotTilemap && !hasTilemapLayer(doc_->sprite()))
        initial.kind = ExportKind::Spritesheet; // este sprite não tem o que exportar para o Godot
    const QString ext = initial.kind == ExportKind::Gif            ? QStringLiteral(".gif")
                        : initial.kind == ExportKind::GodotTilemap ? QStringLiteral(".tscn")
                                                                   : QStringLiteral(".png");
    initial.path = QDir(folder).filePath(documentBaseName() + ext);
    return initial;
}

void MainWindow::onExport()
{
    canvas_->finishInteraction();
    const std::optional<ExportRequest> request = askExport(initialExportRequest());
    if (!request)
        return;
    lastExport_ = *request;

    if (request->kind == ExportKind::GodotTilemap) { // o mapa, sem quadros, tags nem variações
        QString error;
        if (!exportGodotTilemap(doc_->sprite(), request->path, &error)) {
            showError(error);
            return;
        }
        const QStringList paths = godotExportPaths(request->path);
        statusBar()->showMessage(tr("Exportado para o Godot: %1, %2 e %3")
                                     .arg(QFileInfo(paths[2]).fileName(), QFileInfo(paths[1]).fileName(),
                                          QFileInfo(paths[0]).fileName()),
                                 kStatusMs);
        return;
    }

    // "Cada variação": o original e cada variação num arquivo (inclusive com "Cada tag").
    const bool eachVariant = request->variant == kExportEachVariant;
    const QStringList paths = eachVariant ? variantExportPaths(doc_->sprite(), request->path)
                                          : QStringList{request->path};
    QStringList written;
    QString error;
    for (int i = 0; i < paths.size(); ++i) {
        ExportOptions options = request->options;
        if (eachVariant)
            options.paletteVariant = i - 1;
        if (!exportOne(*request, paths[i], options, &written, &error)) {
            showError(error);
            return;
        }
    }
    QString shown = QFileInfo(written.value(0)).fileName();
    if (written.size() > 1) {
        const QString count = (request->kind == ExportKind::PngSequence ? tr("%1 sequências") : tr("%1 arquivos"))
                                  .arg(written.size());
        shown = tr("%1 (%2 … %3)").arg(count, shown, QFileInfo(written.last()).fileName());
    } else if (request->kind == ExportKind::PngSequence) {
        ExportOptions options = request->options;
        if (request->tag >= 0 && request->tag < int(doc_->sprite().tags().size()))
            options = tagExportOptions(options, doc_->sprite().tags().at(size_t(request->tag)), request->kind);
        const QStringList sequence =
            pngSequencePaths(request->path, int(exportFrameList(doc_->sprite(), options).size()));
        if (sequence.size() > 1)
            shown = tr("%1 … %2").arg(shown, QFileInfo(sequence.last()).fileName());
    }
    statusBar()->showMessage(tr("Exportado: %1").arg(shown), kStatusMs);
}

// Uma exportação (uma tag, o intervalo ou cada tag) em path; written recebe os arquivos principais.
bool MainWindow::exportOne(const ExportRequest& request, const QString& path, const ExportOptions& base,
                           QStringList* written, QString* error)
{
    const Sprite& sprite = doc_->sprite();
    if (request.tag == kExportEachTag)
        return exportTags(sprite, request.kind, path, base, request.sheet, written, error);
    ExportOptions options = base;
    if (request.tag >= 0 && request.tag < int(sprite.tags().size()))
        options = tagExportOptions(options, sprite.tags().at(size_t(request.tag)), request.kind);
    bool ok = false;
    QString main = path;
    switch (request.kind) {
    case ExportKind::Spritesheet:
        ok = exportSpritesheet(sprite, path, options, request.sheet, error);
        break;
    case ExportKind::Gif:
        ok = exportGif(sprite, path, options, error);
        break;
    case ExportKind::PngSequence:
        ok = exportPngSequence(sprite, path, options, error);
        main = pngSequencePaths(path, int(exportFrameList(sprite, options).size())).value(0);
        break;
    case ExportKind::GodotTilemap: // tratado em onExport
        ok = exportGodotTilemap(sprite, path, error);
        break;
    }
    if (ok)
        written->append(main);
    return ok;
}

// ---- Paletas ----

void MainWindow::onImportPalette()
{
    const QStringList paths =
        askOpenPaths(tr("Importar paleta"), tr("Paletas (*.gpl *.hex);;Paleta do GIMP (*.gpl);;Lista de cores (*.hex)"),
                     false);
    if (paths.isEmpty())
        return;
    QString error;
    const QList<QRgb> colors = loadPaletteFile(paths.first(), &error);
    if (colors.isEmpty()) {
        showError(error);
        return;
    }
    canvas_->finishInteraction();
    setPaletteColors(*doc_, colors, tr("Importar paleta"));
}

void MainWindow::onImportLospec()
{
    const QString slug = askLospecSlug();
    if (slug.isEmpty())
        return;
    statusBar()->showMessage(tr("Baixando a paleta \"%1\" do Lospec…").arg(slug));
    lospec_->fetch(slug);
}

void MainWindow::onExportPalette()
{
    QString path = askSaveFile(tr("Exportar paleta"), QDir(documentFolder()).filePath(documentBaseName() + QStringLiteral(".gpl")),
                               tr("Paleta do GIMP (*.gpl);;Lista de cores (*.hex)"));
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += QStringLiteral(".gpl");
    QString error;
    if (!savePaletteFile(doc_->sprite().palette().colors(), path, &error)) {
        showError(error);
        return;
    }
    statusBar()->showMessage(tr("Paleta exportada: %1").arg(QFileInfo(path).fileName()), kStatusMs);
}

// ---- Arquivos recentes ----

QStringList MainWindow::recentFiles() const
{
    return QSettings().value(kRecentKey).toStringList();
}

void MainWindow::setRecentFiles(const QStringList& files)
{
    QSettings().setValue(kRecentKey, files);
    rebuildRecentMenu();
}

void MainWindow::addRecentFile(const QString& path)
{
    const QString absolute = QFileInfo(path).absoluteFilePath();
    QStringList files = recentFiles();
    files.removeAll(absolute);
    files.prepend(absolute);
    while (files.size() > kMaxRecentFiles)
        files.removeLast();
    setRecentFiles(files);
}

void MainWindow::rebuildRecentMenu()
{
    // As ações antigas saem do menu já e são apagadas depois: uma delas pode ser quem chamou.
    for (QAction* old : recentMenu_->actions()) {
        recentMenu_->removeAction(old);
        old->setParent(nullptr);
        old->deleteLater();
    }
    const QStringList files = recentFiles();
    if (files.isEmpty())
        recentMenu_->addAction(tr("Nenhum arquivo recente"))->setEnabled(false);
    for (int i = 0; i < files.size(); ++i) {
        const QString path = files.at(i);
        QString name = displayFileName(path);
        name.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction* a = recentMenu_->addAction(QStringLiteral("&%1 %2").arg(i + 1).arg(name));
        a->setToolTip(QDir::toNativeSeparators(path));
        connect(a, &QAction::triggered, this, [this, path] { openRecent(path); });
    }
    recentMenu_->addSeparator();
    QAction* clear = recentMenu_->addAction(tr("Limpar lista"), this, [this] { setRecentFiles({}); });
    clear->setEnabled(!files.isEmpty());
}

void MainWindow::openRecent(const QString& path)
{
    if (!QFileInfo::exists(path)) {
        showError(tr("O arquivo \"%1\" não existe mais.").arg(QFileInfo(path).fileName()));
        QStringList files = recentFiles();
        files.removeAll(path);
        setRecentFiles(files);
        return;
    }
    openFile(path);
}

// ---- Recuperação ----

void MainWindow::autosaveNow()
{
    if (!recovery_ || !recovery_->isActive() || !doc_ || !doc_->isModified() || autosavedSerial_ == changeSerial_)
        return;
    QString error;
    if (recovery_->save(doc_->sprite(), doc_->filePath(), doc_->displayName(), &error))
        autosavedSerial_ = changeSerial_;
    else
        statusBar()->showMessage(tr("Não foi possível gravar a cópia de recuperação: %1").arg(error), kStatusMs);
}

void MainWindow::offerRecovery()
{
    const QString dir = RecoverySession::defaultDir();
    const QList<RecoveryEntry> orphans = RecoverySession::orphans(dir);
    if (orphans.isEmpty())
        return;
    const RecoveryEntry entry = orphans.first();
    switch (askRestore(entry)) {
    case QMessageBox::Yes: {
        canvas_->finishInteraction();
        if (!maybeSave())
            return;
        QString error;
        bool declined = false;
        std::unique_ptr<Sprite> sprite = loadProject(entry.projectFile, entry.name, &error, &declined);
        if (declined)
            return; // fica para a próxima vez
        if (!sprite) {
            showError(tr("Não foi possível restaurar \"%1\".\n%2").arg(entry.name, error));
            RecoverySession::discard(dir, entry.id);
            return;
        }
        auto doc = std::make_unique<Document>(std::move(sprite));
        doc->setFilePath(entry.originalPath);
        doc->markUnsaved();
        setDocument(std::move(doc));
        RecoverySession::discard(dir, entry.id);
        return;
    }
    case QMessageBox::Discard:
        RecoverySession::discard(dir, entry.id);
        return;
    default:
        return; // fica para a próxima vez
    }
}

// ---- Modo toque ----

void MainWindow::createTouchShell()
{
    TouchShellParts parts;
    parts.canvas = takeCentralWidget(); // o canvas passa para a TouchShell
    parts.tools = toolGroup_->actions();
    parts.palette = new TouchPaletteBox(swatches_, palettePanel_);
    parts.panels = {{tr("Camadas"), scrollable(layersPanel_)},
                    {tr("Quadros"), scrollable(timelinePanel_)},
                    {tr("Prévia"), scrollable(previewPanel_)},
                    {tr("Pincel"), scrollable(toolOptionsPanel_)},
                    {tr("Tileset"), scrollable(tilesetPanel_)}};
    auto* menuAction = new QAction(tr("Menu"), this);
    menuAction->setObjectName(QStringLiteral("touch-menu-action"));
    parts.menu = menuAction;
    parts.undo = undoAction_;
    parts.redo = redoAction_;
    parts.play = playAction_;
    parts.swapColors = swapAction_;

    // Barra de contexto: textos curtos das ações de seleção, e Confirmar/Cancelar do conteúdo solto.
    auto contextAction = [this](const QString& text, std::function<void()> slot) {
        auto* a = new QAction(text, this);
        connect(a, &QAction::triggered, this, std::move(slot));
        return a;
    };
    confirmAction_ = contextAction(tr("Confirmar"), [this] { canvas_->commitFloating(); });
    confirmAction_->setObjectName(QStringLiteral("confirm-floating"));
    cancelAction_ = contextAction(tr("Cancelar"), [this] { canvas_->cancelFloating(); });
    cancelAction_->setObjectName(QStringLiteral("cancel-floating"));
    parts.context = {contextAction(tr("Recortar"), [this] { cut(); }),
                     contextAction(tr("Copiar"), [this] { copy(); }),
                     contextAction(tr("Colar"), [this] { paste(); }),
                     contextAction(tr("Girar"), [this] { rotate(true); }),
                     contextAction(tr("Espelhar ↔"), [this] { flip(Qt::Horizontal); }),
                     contextAction(tr("Espelhar ↕"), [this] { flip(Qt::Vertical); }),
                     confirmAction_,
                     cancelAction_};

    shell_ = new TouchShell(parts, this);
    shell_->setObjectName(QStringLiteral("touch-shell"));
    setCentralWidget(shell_);
    connect(canvas_, &CanvasView::zoomGesture, shell_, &TouchShell::showZoom);
    connect(canvas_, &CanvasView::floatingChanged, this, &MainWindow::updateContextBar);

    // Menu ☰: os mesmos submenus da barra de menus (itens da altura de um dedo pelo touchStyleSheet).
    touchMenu_ = new QMenu(this);
    touchMenu_->setObjectName(QStringLiteral("touch-menu"));
    touchMenu_->addActions(menuBar()->actions());
    std::function<void(QMenu*)> adapt = [&](QMenu* menu) {
        menu->installEventFilter(this); // Voltar fecha o menu
        for (QAction* a : menu->actions()) {
            if (a->menu())
                adapt(a->menu());
            else if (!a->shortcuts().isEmpty() && a->shortcutContext() != Qt::WidgetShortcut)
                addAction(a); // com a barra de menus escondida, os atalhos vêm da janela
        }
    };
    adapt(touchMenu_);
    connect(menuAction, &QAction::triggered, this,
            [this] { touchMenu_->popup(shell_->mapToGlobal(QPoint(0, kTouchTarget + kTouchSpacing))); });
    menuBar()->hide();
    updateContextBar();
}

void MainWindow::updateContextBar()
{
    if (!shell_)
        return;
    const bool floating = canvas_->hasFloating();
    confirmAction_->setEnabled(floating);
    cancelAction_->setEnabled(floating);
    shell_->setContextVisible(floating || (doc_ && !doc_->selection().isEmpty()));
}

bool MainWindow::eventFilter(QObject* watched, QEvent* ev)
{
    // Voltar num menu do modo toque fecha esse menu, como Esc.
    if ((ev->type() == QEvent::KeyPress || ev->type() == QEvent::KeyRelease)
        && static_cast<QKeyEvent*>(ev)->key() == Qt::Key_Back) {
        if (auto* menu = qobject_cast<QMenu*>(watched)) {
            if (ev->type() == QEvent::KeyPress) {
                QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                QCoreApplication::sendEvent(menu, &esc);
            }
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, ev);
}

void MainWindow::keyPressEvent(QKeyEvent* ev)
{
    // Voltar (modo toque): fecha o painel aberto; senão fecha a janela, que pergunta sobre alterações.
    if (ev->key() == Qt::Key_Back && shell_) {
        ev->accept();
        if (!ev->isAutoRepeat() && !(shell_ && shell_->handleBack()))
            close();
        return;
    }
    QMainWindow::keyPressEvent(ev);
}

void MainWindow::keyReleaseEvent(QKeyEvent* ev)
{
    if (ev->key() == Qt::Key_Back && shell_) {
        ev->accept();
        return;
    }
    QMainWindow::keyReleaseEvent(ev);
}
