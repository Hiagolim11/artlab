#pragma once

#include "AnimationPlayer.h"
#include "CanvasOps.h"
#include "ExportDialog.h"
#include "Import.h"
#include "ColorRamp.h"
#include "ColorReplace.h"
#include "Outline.h"
#include "PaletteVariants.h"
#include "Recovery.h"
#include "Rotate.h"
#include "Shortcuts.h"
#include "SpriteSlices.h"
#include "TagDialog.h"
#include "UiMode.h"

#include <QHash>
#include <QMainWindow>
#include <QMessageBox>

#include <functional>
#include <memory>
#include <optional>

class AnimationStudio;
class ApiKeyStore;
class LospecFetcher;
class PixelLabClient;
class CanvasView;
class ColorSwatches;
class Document;
class DockTitleBar;
class LogoWidget;
class PreferencesDialog;
class PulseOverlay;
class QToolBar;
class QToolButton;
struct Theme;
class ThemeManager;
enum class EffectsLevel;
class LayersPanel;
class PalettePanel;
class PreviewPanel;
class QAction;
class QActionGroup;
class QDockWidget;
class QLabel;
class QMenu;
class QTimer;
class TilesetPanel;
class TimelinePanel;
class TouchShell;
class ToolOptionsPanel;
class Sprite;
struct NewSpriteOptions;
enum class Tool;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    // Começa com um sprite 32×32 transparente. options: janela clássica ou de toque.
    explicit MainWindow(QWidget* parent = nullptr, const MainWindowOptions& options = {});
    ~MainWindow() override;

    const MainWindowOptions& options() const { return options_; }
    Document* document() const { return doc_.get(); }
    CanvasView* canvas() const { return canvas_; }
    ColorSwatches* swatches() const { return swatches_; }
    PalettePanel* palettePanel() const { return palettePanel_; }
    LayersPanel* layersPanel() const { return layersPanel_; }
    ToolOptionsPanel* toolOptionsPanel() const { return toolOptionsPanel_; }
    TimelinePanel* timelinePanel() const { return timelinePanel_; }
    LospecFetcher* lospecFetcher() const { return lospec_; }
    PreviewPanel* previewPanel() const { return previewPanel_; }
    TilesetPanel* tilesetPanel() const { return tilesetPanel_; }
    // Tema e efeitos (Ver › Tema, Ver › Efeitos, Editar › Preferências…).
    ThemeManager* themes() const { return themes_; }
    // Reprodução no editor: move o quadro atual da timeline e do canvas.
    AnimationPlayer& player() { return player_; }
    // Estúdio de Animação (Janela › Estúdio de Animação, F6, botões Desenhar | Animar): ocupa o lugar do canvas
    // e esconde docks e barra de ferramentas; ao voltar, tudo fica como estava.
    AnimationStudio* studio() const { return studio_; }
    ApiKeyStore* apiKeys() const { return keys_; }
    PixelLabClient* pixelLab() const { return pixelLab_; }
    void setStudioMode(bool on);
    bool studioMode() const { return studioMode_; }

    void setDocument(std::unique_ptr<Document> doc);
    bool openFile(const QString& path);        // pergunta sobre alterações antes; em erro mantém o documento atual
    bool saveTo(const QString& path);          // em erro mostra a mensagem
    bool newSprite(const NewSpriteOptions& o); // pergunta sobre alterações antes

    // Cópia de recuperação (o timer de 2 min chama): só grava se o documento está modificado
    // e mudou desde a última cópia.
    void autosaveNow();
    // Depois de mostrar a janela: oferece restaurar a cópia mais nova deixada por um travamento.
    void offerRecovery();
    // Arquivos recentes (mais recente primeiro, até 10), compartilhados entre as janelas.
    QStringList recentFiles() const;

    // Ganchos para teste (padrão = diálogos reais).
    std::function<QMessageBox::StandardButton(const QString& docName)> askSaveChanges; // Save | Discard | Cancel
    std::function<void(const QString& message)> showError;
    std::function<QString(const QString& suggestedPath)> askSavePath; // "" = cancelou
    std::function<QStringList(const QString& title, const QString& filter, bool multiple)> askOpenPaths; // vazio = cancelou
    std::function<QString(const QString& title, const QString& suggested, const QString& filter)> askSaveFile;
    std::function<std::optional<ExportRequest>(const ExportRequest& initial)> askExport;
    std::function<std::optional<SliceOptions>(const QImage& image)> askSlice;
    // Imagem › Tamanho da tela… e Redimensionar sprite… (nullopt = cancelou).
    std::function<std::optional<std::pair<QSize, CanvasAnchor>>(QSize current)> askCanvasSize;
    std::function<std::optional<QSize>(QSize current)> askSpriteSize;
    // Quadro › Nova tag… e clique numa tag da timeline (nullopt = cancelou).
    std::function<std::optional<TagDialogResult>(const FrameTag& initial, bool editing)> askTag;
    // Arquivo › Importar paleta do Lospec…: o nome da paleta ("" = cancelou).
    std::function<QString()> askLospecSlug;
    // Imagem › Contorno… (recebe a cor principal; nullopt = cancelou).
    std::function<std::optional<OutlineOptions>(QRgb color)> askOutline;
    // Imagem › Trocar cor… (recebe as cores principal e secundária; nullopt = cancelou).
    std::function<std::optional<ColorReplaceOptions>(QRgb from, QRgb to)> askReplaceColor;
    // Imagem › Gerar rampa de cores… e Paleta › Rampa… (recebe a cor principal como base; nullopt = cancelou).
    std::function<std::optional<RampOptions>(QRgb base)> askRamp;
    // Imagem › Girar… (recebe o conteúdo da seleção, ou da cel; nullopt = cancelou).
    std::function<std::optional<RotateOptions>(const QImage& content)> askRotate;
    // Yes = restaurar, Discard = descartar, outro = perguntar de novo da próxima vez.
    std::function<QMessageBox::StandardButton(const RecoveryEntry& entry)> askRestore;
    // Projeto acima do limite de pixels ao abrir: true = abrir mesmo assim.
    std::function<bool(const QString& fileName)> askOpenLarge;
    // Mostra o "Sobre o ArtLab" (padrão: QMessageBox::about).
    std::function<void(const QString& title, const QString& text)> showAbout;
    // O Estúdio tem tomadas fora do projeto ou uma geração rodando e o documento vai sair: true = descartar.
    std::function<bool()> askDiscardStudioWork;
    // Mostra as Preferências (padrão: dialog.exec()).
    std::function<int(PreferencesDialog& dialog)> execPreferences;
    // Editar › Atalhos de teclado: a lista editada, ou nullopt se cancelou.
    std::function<std::optional<QList<ShortcutEntry>>(const QList<ShortcutEntry>& entries)> askShortcuts;
    // Imagem › Slices… e Editar › Nova slice da seleção: a lista editada (current = a escolhida, −1 sem slices), ou
    // nullopt se cancelou.
    std::function<std::optional<std::vector<SpriteSlice>>(const std::vector<SpriteSlice>& slices, int current)>
        askSpriteSlices;
    // Imagem › Variações de paleta…: a lista editada (current = a vista no canvas ou a primeira, −1 sem variações),
    // ou nullopt se cancelou.
    std::function<std::optional<std::vector<PaletteVariant>>(const std::vector<PaletteVariant>& variants,
                                                             int current)>
        askPaletteVariants;
    // Tilemap: tamanho da peça da camada nova (locked válido = o sprite já tem peças desse tamanho, que não muda).
    std::function<std::optional<QSize>(QSize locked)> askTilemapLayer;
    // Novo terreno: nome e cor; number é o N de "Terreno N".
    std::function<std::optional<std::pair<QString, QRgb>>(int number)> askTerrain;
    std::function<QString()> askTilesetImage; // "" = cancelou
    // Animar peça ou terreno: quantos quadros (2–16); current é a contagem atual (1 = parada), title o do diálogo.
    std::function<std::optional<int>(int current, const QString& title)> askTileFrames;

protected:
    void closeEvent(QCloseEvent* ev) override;
    void changeEvent(QEvent* ev) override;
    void showEvent(QShowEvent* ev) override;
    void hideEvent(QHideEvent* ev) override;
    void keyPressEvent(QKeyEvent* ev) override;
    void keyReleaseEvent(QKeyEvent* ev) override;
    bool eventFilter(QObject* watched, QEvent* ev) override;

private:
    void createActions();
    void createToolBar();
    void createDocks();
    void createStatusBar();
    void createThemeControls();
    void createHelpMenu();
    void createStudio();
    void syncStudioControls();
    void openPreferences(bool aiTab);
    void createTouchShell();
    void updateContextBar();
    void applyTheme(const Theme& theme);
    void applyEffectsLevel(EffectsLevel level);
    void updateToolPulse();
    void onPreferences();
    void onShortcuts();
    void buildShortcutRegistry();
    void applySavedShortcuts();
    void refreshToolTips();
    QDockWidget* addPanel(QWidget* panel, const QString& title, const char* objectName,
                          Qt::DockWidgetArea area = Qt::RightDockWidgetArea);
    void releaseDocument(Document* doc);
    void updateUndoActions();
    void undo();
    void redo();
    void cut();
    void copy();
    void paste();
    void deleteSelection();
    void selectAll();
    void deselect();
    void invertSelection();
    void flip(Qt::Orientation orientation);
    void rotate(bool clockwise);
    void onOutline();
    void onReplaceColor();
    void onColorRamp();
    void onRotateAny();
    void onBrushFromSelection();
    void onSliceFromSelection();
    void onEditSlices();
    void onEditPaletteVariants();
    void onNewTilemapLayer();
    void onNewTerrain();
    void onImportTileset();
    void onTileFromSelection();
    void onAnimateTile(int tile);
    void onAnimateTerrain(int terrain);
    void syncTilemapActions(); // "Novo terreno…" só com tamanho de peça
    void showTilesetPanel();
    void syncPaletteVariants();          // submenu Ver › Variação de paleta e "Paleta ligada" ← documento
    void setViewedVariant(int index);    // canvas, Prévia e a marca no submenu (−1 = Original)
    void showPaletteVariant(int index);  // escolha no submenu
    bool exportOne(const ExportRequest& request, const QString& path, const ExportOptions& options,
                   QStringList* written, QString* error);
    void onCanvasSize();
    void onSpriteSize();
    void newTag();          // nos quadros selecionados da timeline
    void editTag(int index); // clique na barra da tag
    void updateTitle();
    void updateSizeLabel();
    void updateZoomLabel(int zoom);
    void updateFrameLabel();
    void syncOnionAction();
    void setPlaying(bool play);
    void stepFrame(int delta);
    void newFrame(bool duplicate);
    void newLinkedFrame();
    void onLinkCels(bool link);
    void deleteCurrentFrame();
    bool maybeSave();
    bool save();
    bool saveAs();
    void onNew();
    void onOpen();
    std::unique_ptr<Sprite> loadProject(const QString& path, const QString& name, QString* error, bool* declined);
    void onImportPng();
    void onImportSequence();
    void onImportSpritesheet();
    void onImportReference();
    void adoptImported(std::unique_ptr<Sprite> sprite, const QString& error);
    void onExport();
    ExportRequest initialExportRequest() const;
    void onImportPalette();
    void onImportLospec();
    void onExportPalette();
    void addRecentFile(const QString& path);
    void setRecentFiles(const QStringList& files);
    void rebuildRecentMenu();
    void openRecent(const QString& path);
    QString documentFolder() const;
    QString documentBaseName() const;

    std::unique_ptr<Document> doc_;
    RotateOptions lastRotate_; // o diálogo Girar reabre com o último ângulo e método (só nesta sessão)
    RampOptions lastRamp_; // o diálogo de rampa reabre com os últimos valores (só nesta sessão)
    MainWindowOptions options_;
    ThemeManager* themes_ = nullptr;
    LogoWidget* logo_ = nullptr;
    QToolButton* themeButton_ = nullptr;
    QWidget* menuCorner_ = nullptr; // Desenhar | Animar e o botão de tema
    QToolButton* drawModeButton_ = nullptr;
    QToolButton* animateModeButton_ = nullptr;
    ApiKeyStore* keys_ = nullptr;
    PixelLabClient* pixelLab_ = nullptr;
    AnimationStudio* studio_ = nullptr;
    QAction* studioAction_ = nullptr;
    QWidget* drawCentral_ = nullptr; // canvas ou TouchShell, guardado enquanto o Estúdio ocupa o centro
    QByteArray drawState_;           // docks e barra de ferramentas de antes do Estúdio
    bool studioMode_ = false;
    QToolBar* toolsBar_ = nullptr;
    PulseOverlay* toolPulse_ = nullptr;
    QActionGroup* themeGroup_ = nullptr;
    QActionGroup* effectsGroup_ = nullptr;
    QList<DockTitleBar*> titleBars_;
    CanvasView* canvas_ = nullptr;
    ColorSwatches* swatches_ = nullptr;
    PalettePanel* palettePanel_ = nullptr;
    LayersPanel* layersPanel_ = nullptr;
    ToolOptionsPanel* toolOptionsPanel_ = nullptr;
    TimelinePanel* timelinePanel_ = nullptr;
    LospecFetcher* lospec_ = nullptr;
    PreviewPanel* previewPanel_ = nullptr;
    TilesetPanel* tilesetPanel_ = nullptr;
    QDockWidget* tilesetDock_ = nullptr;
    QAction* newTerrainAction_ = nullptr;
    AnimationPlayer player_;
    QAction* playAction_ = nullptr;
    QAction* onionAction_ = nullptr;
    QMenu* viewMenu_ = nullptr;
    QMenu* recentMenu_ = nullptr;
    std::unique_ptr<RecoverySession> recovery_;
    QTimer* autosaveTimer_ = nullptr;
    quint64 changeSerial_ = 0;    // sobe a cada mudança da pilha de desfazer ou troca de documento
    quint64 autosavedSerial_ = 0; // valor na última cópia de recuperação
    std::optional<ExportRequest> lastExport_;
    QActionGroup* toolGroup_ = nullptr;
    QList<std::pair<Tool, QAction*>> toolActions_;
    // Dica de cada ferramenta: nome e complemento; o atalho atual entra entre os dois ("Linha (L) — Shift trava…").
    QHash<QAction*, std::pair<QString, QString>> toolTips_;
    struct ShortcutAction
    {
        QString id;
        QAction* action;
        QList<QKeySequence> defaults;
    };
    QList<ShortcutAction> shortcutActions_;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QAction* swapAction_ = nullptr;
    QAction* showSlicesAction_ = nullptr; // Ver › Slices
    QAction* paletteLinkedAction_ = nullptr; // Imagem › Paleta ligada ao desenho
    QMenu* variantMenu_ = nullptr;           // Ver › Variação de paleta
    QActionGroup* variantGroup_ = nullptr;
    QAction* originalVariantAction_ = nullptr;
    QList<QAction*> variantActions_;
    QStringList variantNames_;  // nomes no submenu (refeito só quando mudam)
    int viewedVariant_ = -1;    // a vista no canvas e na Prévia
    QString viewedVariantName_; // para seguir a variação vista quando a lista muda
    // Modo toque.
    TouchShell* shell_ = nullptr;
    QMenu* touchMenu_ = nullptr;
    QAction* confirmAction_ = nullptr;
    QAction* cancelAction_ = nullptr;
    QLabel* sizeLabel_ = nullptr;
    QLabel* zoomLabel_ = nullptr;
    QLabel* positionLabel_ = nullptr;
    QLabel* frameLabel_ = nullptr;
};
