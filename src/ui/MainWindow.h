#pragma once

#include <QMainWindow>
#include <QMessageBox>

#include <functional>
#include <memory>

class CanvasView;
class ColorSwatches;
class Document;
class LayersPanel;
class PalettePanel;
class QAction;
class QActionGroup;
class QDockWidget;
class QLabel;
class QMenu;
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
    QDockWidget* addPanel(QWidget* panel, const QString& title, const char* objectName);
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
    QMenu* viewMenu_ = nullptr;
    QActionGroup* toolGroup_ = nullptr;
    QList<std::pair<Tool, QAction*>> toolActions_;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QLabel* sizeLabel_ = nullptr;
    QLabel* zoomLabel_ = nullptr;
    QLabel* positionLabel_ = nullptr;
};
