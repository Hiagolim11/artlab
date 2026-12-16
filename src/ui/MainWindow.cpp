#include "MainWindow.h"

#include "CanvasView.h"
#include "ColorSwatches.h"
#include "Document.h"
#include "NewSprite.h"
#include "NewSpriteDialog.h"
#include "PxaFormat.h"
#include "Sprite.h"

#include <QActionGroup>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QToolBar>
#include <QUndoStack>

namespace {
QString fileFilter()
{
    return MainWindow::tr("Projeto ArtLab (*.pxa)");
}
} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    askSaveChanges = [this](const QString& docName) {
        QMessageBox box(QMessageBox::Warning, tr("ArtLab"), tr("Salvar alterações em \"%1\"?").arg(docName),
                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
        box.setInformativeText(tr("As alterações serão perdidas se você não salvar."));
        box.button(QMessageBox::Save)->setText(tr("Salvar"));
        box.button(QMessageBox::Discard)->setText(tr("Não salvar"));
        box.button(QMessageBox::Cancel)->setText(tr("Cancelar"));
        box.setDefaultButton(QMessageBox::Save);
        return static_cast<QMessageBox::StandardButton>(box.exec());
    };
    showError = [this](const QString& message) { QMessageBox::warning(this, tr("ArtLab"), message); };
    askSavePath = [this](const QString& suggested) {
        return QFileDialog::getSaveFileName(this, tr("Salvar como"), suggested, fileFilter());
    };

    canvas_ = new CanvasView(this);
    setCentralWidget(canvas_);
    swatches_ = new ColorSwatches(this);
    canvas_->setColors(swatches_->primary(), swatches_->secondary());
    connect(swatches_, &ColorSwatches::colorsChanged, canvas_, &CanvasView::setColors);

    createActions();
    createStatusBar();
    resize(1280, 800);

    setDocument(std::make_unique<Document>(createSprite(NewSpriteOptions{})));
}

MainWindow::~MainWindow()
{
    // A vista solta o documento antes de ele ser destruído.
    canvas_->setDocument(nullptr);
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
    a = file->addAction(tr("Salvar"), this, [this] { save(); });
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
    a = file->addAction(tr("Salvar como…"), this, [this] { saveAs(); });
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    file->addSeparator();
    a = file->addAction(tr("Sair"), this, &QWidget::close);
    a->setShortcut(QKeySequence::Quit);

    editMenu_ = menuBar()->addMenu(tr("Editar"));

    QMenu* view = menuBar()->addMenu(tr("Ver"));
    a = view->addAction(tr("Ajustar à janela"), canvas_, &CanvasView::zoomToFit);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    a = view->addAction(tr("100%"), canvas_, &CanvasView::zoomTo100);
    a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_1));
    view->addSeparator();
    QAction* grid = view->addAction(tr("Grade de pixel"));
    grid->setCheckable(true);
    grid->setChecked(canvas_->gridVisible());
    connect(grid, &QAction::toggled, canvas_, &CanvasView::setGridVisible);

    QToolBar* tools = addToolBar(tr("Ferramentas"));
    tools->setObjectName(QStringLiteral("toolsToolBar"));
    tools->setMovable(false);
    auto* group = new QActionGroup(this);
    group->setExclusive(true);
    QAction* pencil = tools->addAction(tr("Lápis"));
    pencil->setShortcut(QKeySequence(Qt::Key_B));
    pencil->setToolTip(tr("Lápis (B)"));
    pencil->setCheckable(true);
    pencil->setChecked(true);
    group->addAction(pencil);
    QAction* eraser = tools->addAction(tr("Borracha"));
    eraser->setShortcut(QKeySequence(Qt::Key_E));
    eraser->setToolTip(tr("Borracha (E)"));
    eraser->setCheckable(true);
    group->addAction(eraser);
    connect(pencil, &QAction::triggered, canvas_, [this] { canvas_->setTool(Tool::Pencil); });
    connect(eraser, &QAction::triggered, canvas_, [this] { canvas_->setTool(Tool::Eraser); });
    tools->addSeparator();
    tools->addWidget(swatches_);

    QAction* swap = new QAction(tr("Trocar cores"), this);
    swap->setShortcut(QKeySequence(Qt::Key_X));
    connect(swap, &QAction::triggered, swatches_, &ColorSwatches::swap);
    addAction(swap);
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
    statusBar()->addPermanentWidget(sizeLabel_);
    statusBar()->addPermanentWidget(zoomLabel_);

    connect(canvas_, &CanvasView::zoomChanged, this, &MainWindow::updateZoomLabel);
    connect(canvas_, &CanvasView::hoverPixelChanged, this, [this](QPoint pixel, bool inside) {
        positionLabel_->setText(inside ? tr("x %1, y %2").arg(pixel.x()).arg(pixel.y()) : QString());
    });
}

void MainWindow::setDocument(std::unique_ptr<Document> doc)
{
    if (!doc)
        return;
    std::unique_ptr<Document> old = std::move(doc_);
    doc_ = std::move(doc);
    canvas_->setDocument(doc_.get());
    rebuildUndoActions();
    connect(doc_.get(), &Document::modifiedChanged, this, &QWidget::setWindowModified);
    connect(doc_.get(), &Document::filePathChanged, this, &MainWindow::updateTitle);
    updateTitle();
    updateSizeLabel();
    updateZoomLabel(canvas_->view().zoom());
    positionLabel_->clear();
    // `old` é destruído aqui, depois que a vista e as ações já o soltaram.
}

void MainWindow::rebuildUndoActions()
{
    delete undoAction_;
    delete redoAction_;
    undoAction_ = doc_->undoStack().createUndoAction(this, tr("Desfazer"));
    undoAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Z));
    redoAction_ = doc_->undoStack().createRedoAction(this, tr("Refazer"));
    redoAction_->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Y), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)});
    editMenu_->addAction(undoAction_);
    editMenu_->addAction(redoAction_);
}

void MainWindow::updateTitle()
{
    setWindowTitle(tr("%1[*] — ArtLab").arg(doc_->displayName()));
    setWindowModified(doc_->isModified());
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
    QString error;
    if (!savePxa(doc_->sprite(), path, &error)) {
        showError(error);
        return false;
    }
    doc_->setFilePath(path);
    doc_->markSaved();
    updateTitle();
    return true;
}

bool MainWindow::openFile(const QString& path)
{
    if (!maybeSave())
        return false;
    QString error;
    std::unique_ptr<Sprite> sprite = loadPxa(path, &error);
    if (!sprite) {
        showError(error);
        return false;
    }
    auto doc = std::make_unique<Document>(std::move(sprite));
    doc->setFilePath(path);
    setDocument(std::move(doc));
    return true;
}

bool MainWindow::newSprite(const NewSpriteOptions& o)
{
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
    if (dialog.exec() == QDialog::Accepted)
        newSprite(dialog.options());
}

void MainWindow::onOpen()
{
    const QString dir = doc_->filePath().isEmpty() ? QDir::homePath() : QFileInfo(doc_->filePath()).absolutePath();
    const QString path = QFileDialog::getOpenFileName(this, tr("Abrir"), dir, fileFilter());
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::closeEvent(QCloseEvent* ev)
{
    if (maybeSave())
        ev->accept();
    else
        ev->ignore();
}
