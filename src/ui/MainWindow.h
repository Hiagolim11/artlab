#pragma once

#include <QMainWindow>
#include <QMessageBox>

#include <functional>
#include <memory>

class CanvasView;
class ColorSwatches;
class Document;
class QAction;
class QLabel;
class QMenu;
struct NewSpriteOptions;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr); // começa com um sprite 32×32 transparente
    ~MainWindow() override;

    Document* document() const { return doc_.get(); }
    CanvasView* canvas() const { return canvas_; }
    ColorSwatches* swatches() const { return swatches_; }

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
    void createStatusBar();
    void rebuildUndoActions();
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
    QMenu* editMenu_ = nullptr;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QLabel* sizeLabel_ = nullptr;
    QLabel* zoomLabel_ = nullptr;
    QLabel* positionLabel_ = nullptr;
};
