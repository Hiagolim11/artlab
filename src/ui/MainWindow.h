#pragma once

#include "AnimationPlayer.h"

#include <QMainWindow>
#include <QMessageBox>

#include <functional>
#include <memory>

class CanvasView;
class ColorSwatches;
class Document;
class LayersPanel;
class PalettePanel;
class PreviewPanel;
class QAction;
class QActionGroup;
class QDockWidget;
class QLabel;
class QMenu;
class TimelinePanel;
class ToolOptionsPanel;
struct NewSpriteOptions;
enum class Tool;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr); // começa com um sprite 32×32 transparente
    ~MainWindow() override;

    Document* document() const { return doc_.get(); }
    CanvasView* canvas() const { return canvas_; }
    ColorSwatches* swatches() const { return swatches_; }
    PalettePanel* palettePanel() const { return palettePanel_; }
    LayersPanel* layersPanel() const { return layersPanel_; }
    ToolOptionsPanel* toolOptionsPanel() const { return toolOptionsPanel_; }
    TimelinePanel* timelinePanel() const { return timelinePanel_; }
    PreviewPanel* previewPanel() const { return previewPanel_; }
    // Reprodução no editor: move o quadro atual da timeline e do canvas.
    AnimationPlayer& player() { return player_; }

    void setDocument(std::unique_ptr<Document> doc);
    bool openFile(const QString& path);        // pergunta sobre alterações antes; em erro mantém o documento atual
    bool saveTo(const QString& path);          // em erro mostra a mensagem
    bool newSprite(const NewSpriteOptions& o); // pergunta sobre alterações antes

    // Ganchos para teste (padrão = diálogos reais).
    std::function<QMessageBox::StandardButton(const QString& docName)> askSaveChanges; // Save | Discard | Cancel
    std::function<void(const QString& message)> showError;
    std::function<QString(const QString& suggestedPath)> askSavePath; // "" = cancelou

protected:
    void closeEvent(QCloseEvent* ev) override;

private:
    void createActions();
    void createToolBar();
    void createDocks();
    void createStatusBar();
    QDockWidget* addPanel(QWidget* panel, const QString& title, const char* objectName,
                          Qt::DockWidgetArea area = Qt::RightDockWidgetArea);
    void updateUndoActions();
    void undo();
    void redo();
    void cut();
    void copy();
    void paste();
    void deleteSelection();
    void selectAll();
    void deselect();
    void flip(Qt::Orientation orientation);
    void rotate(bool clockwise);
    void updateTitle();
    void updateSizeLabel();
    void updateZoomLabel(int zoom);
    void updateFrameLabel();
    void syncOnionAction();
    void setPlaying(bool play);
    void stepFrame(int delta);
    void newFrame(bool duplicate);
    void deleteCurrentFrame();
    bool maybeSave();
    bool save();
    bool saveAs();
    void onNew();
    void onOpen();

    std::unique_ptr<Document> doc_;
    CanvasView* canvas_ = nullptr;
    ColorSwatches* swatches_ = nullptr;
    PalettePanel* palettePanel_ = nullptr;
    LayersPanel* layersPanel_ = nullptr;
    ToolOptionsPanel* toolOptionsPanel_ = nullptr;
    TimelinePanel* timelinePanel_ = nullptr;
    PreviewPanel* previewPanel_ = nullptr;
    AnimationPlayer player_;
    QAction* playAction_ = nullptr;
    QAction* onionAction_ = nullptr;
    QMenu* viewMenu_ = nullptr;
    QActionGroup* toolGroup_ = nullptr;
    QList<std::pair<Tool, QAction*>> toolActions_;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QLabel* sizeLabel_ = nullptr;
    QLabel* zoomLabel_ = nullptr;
    QLabel* positionLabel_ = nullptr;
    QLabel* frameLabel_ = nullptr;
};
