#include <QtTest>

#include <QCheckBox>
#include <QClipboard>
#include <QDockWidget>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolBar>

#include "AnimationPlayer.h"
#include "CanvasView.h"
#include "ColorSwatches.h"
#include "Document.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "LayersPanel.h"
#include "MainWindow.h"
#include "NewSprite.h"
#include "PalettePanel.h"
#include "PreviewPanel.h"
#include "PxaFormat.h"
#include "Sprite.h"
#include "StrokeSession.h"
#include "TimelinePanel.h"
#include "ToolOptionsPanel.h"

namespace {
void paint(Document& doc, QPoint from, QPoint to, QRgb color = qRgba(255, 0, 0, 255))
{
    StrokeSession s(doc, 0, 0, color, StrokeSession::Mode::Paint);
    s.addPoint(from);
    s.addPoint(to);
}

QAction* findAction(QWidget* w, const QString& text)
{
    for (QAction* a : w->findChildren<QAction*>())
        if (a->text() == text)
            return a;
    return nullptr;
}

QAction* undoAction(QWidget* w)
{
    for (QAction* a : w->findChildren<QAction*>())
        if (a->text() == QStringLiteral("Desfazer") || a->text().startsWith(QStringLiteral("Desfazer ")))
            return a;
    return nullptr;
}

QPoint at(MainWindow& w, QPoint pixel)
{
    return w.canvas()->view().pixelRectToWidget(QRect(pixel, QSize(1, 1))).center().toPoint();
}

// Mostra a janela com o canvas em foco.
bool showActive(MainWindow& w)
{
    w.show();
    w.activateWindow();
    if (!QTest::qWaitForWindowActive(&w))
        return false;
    w.canvas()->setFocus();
    return true;
}

// Dois "Novo quadro" pelo menu: 3 quadros, o atual é o último.
void addTwoFrames(MainWindow& w)
{
    findAction(&w, QStringLiteral("Novo quadro"))->trigger();
    findAction(&w, QStringLiteral("Novo quadro"))->trigger();
}

// Pinta (1,1), seleciona só esse pixel e o arrasta com a ferramenta Mover até (4,4).
void floatPixelTo44(MainWindow& w)
{
    paint(*w.document(), {1, 1}, {1, 1});
    w.document()->setSelection(QRect(1, 1, 1, 1));
    w.canvas()->setTool(Tool::Move);
    QTest::mousePress(w.canvas(), Qt::LeftButton, {}, at(w, {1, 1}));
    QTest::mouseMove(w.canvas(), at(w, {4, 4}));
    QTest::mouseRelease(w.canvas(), Qt::LeftButton, {}, at(w, {4, 4}));
}
} // namespace

class TstMainWindow : public QObject
{
    Q_OBJECT
    QTemporaryDir tmp;
    int asked = 0;
    QString askedName;
    QStringList errors;

    void hook(MainWindow& w, QMessageBox::StandardButton answer)
    {
        asked = 0;
        askedName.clear();
        errors.clear();
        w.askSaveChanges = [this, answer](const QString& name) {
            ++asked;
            askedName = name;
            return answer;
        };
        w.showError = [this](const QString& m) { errors << m; };
        w.askSavePath = [](const QString&) { return QString(); };
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("ArtLab-teste"));
        QCoreApplication::setApplicationName(QStringLiteral("ArtLab-teste"));
    }
    void init()
    {
        QSettings settings;
        settings.remove(QStringLiteral("janela"));
    }

    void startsWithBlank32()
    {
        MainWindow w;
        QVERIFY(w.document());
        QCOMPARE(w.document()->sprite().width(), 32);
        QCOMPARE(w.document()->sprite().height(), 32);
        QCOMPARE(w.windowTitle(), QStringLiteral("Sem título[*] — ArtLab"));
        QVERIFY(!w.isWindowModified());
        QCOMPARE(w.canvas()->document(), w.document());
    }

    void menusHaveExactTexts()
    {
        MainWindow w;
        QStringList titles;
        for (QAction* a : w.menuBar()->actions())
            titles << a->text();
        QCOMPARE(titles, (QStringList{"Arquivo", "Editar", "Imagem", "Quadro", "Ver"}));
        for (const char* t : {"Novo…", "Abrir…", "Salvar", "Salvar como…", "Sair", "Ajustar à janela", "100%",
                              "Grade de pixel", "Lápis", "Borracha", "Balde", "Linha", "Retângulo", "Elipse",
                              "Seleção", "Mover", "Conta-gotas", "Desfazer", "Refazer", "Recortar", "Copiar",
                              "Colar", "Apagar", "Selecionar tudo", "Desmarcar", "Espelhar horizontal",
                              "Espelhar vertical", "Girar 90° horário", "Girar 90° anti-horário", "Desligada", "8×8",
                              "16×16", "32×32", "64×64", "Novo quadro", "Duplicar quadro", "Apagar quadro",
                              "Quadro anterior", "Próximo quadro", "Tocar/Pausar", "Onion skin", "Quadros",
                              "Prévia"})
            QVERIFY2(findAction(&w, QString::fromUtf8(t)), t);
        QStringList view;
        for (QAction* a : w.menuBar()->actions().last()->menu()->actions())
            if (!a->isSeparator())
                view << a->text();
        QCOMPARE(view, (QStringList{"Ajustar à janela", "100%", "Grade de pixel", "Grade personalizada", "Painéis"}));
    }

    void titleShowsModified()
    {
        MainWindow w;
        paint(*w.document(), {1, 1}, {3, 1});
        QVERIFY(w.isWindowModified());
        QCOMPARE(w.windowTitle(), QStringLiteral("Sem título[*] — ArtLab"));
        w.document()->undoStack().undo();
        QVERIFY(!w.isWindowModified());
    }

    void saveThenOpenRoundTrip()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        paint(*w.document(), {0, 0}, {5, 0});
        const QString path = tmp.filePath(QStringLiteral("a.pxa"));
        QVERIFY(w.saveTo(path));
        QVERIFY(!w.isWindowModified());
        QCOMPARE(w.windowTitle(), QStringLiteral("a.pxa[*] — ArtLab"));

        QVERIFY(w.newSprite(NewSpriteOptions{8, 8, std::nullopt}));
        QCOMPARE(asked, 0);
        QVERIFY(w.openFile(path));
        QCOMPARE(w.document()->filePath(), path);
        QCOMPARE(w.document()->sprite().width(), 32);
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(5, 0), qRgba(255, 0, 0, 255));
        QCOMPARE(w.windowTitle(), QStringLiteral("a.pxa[*] — ArtLab"));
        QVERIFY(errors.isEmpty());
    }

    void openCorruptKeepsCurrentDoc()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        const QString path = tmp.filePath(QStringLiteral("lixo.pxa"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("isto não é um zip");
        f.close();
        Document* before = w.document();
        QVERIFY(!w.openFile(path));
        QCOMPARE(w.document(), before);
        QCOMPARE(errors, QStringList{QStringLiteral("O arquivo está corrompido ou não é um projeto do ArtLab.")});
    }

    void saveFailureShowsError()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        paint(*w.document(), {0, 0}, {1, 0});
        QVERIFY(!w.saveTo(tmp.filePath(QStringLiteral("nao/existe/x.pxa"))));
        QCOMPARE(errors, QStringList{QStringLiteral("Não foi possível salvar o arquivo.")});
        QVERIFY(w.isWindowModified());
        QVERIFY(w.document()->filePath().isEmpty());
    }

    void cancelKeepsUnsavedDoc()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        paint(*w.document(), {1, 1}, {2, 2});
        QVERIFY(!w.newSprite(NewSpriteOptions{16, 16, std::nullopt}));
        QCOMPARE(asked, 1);
        QCOMPARE(askedName, QStringLiteral("Sem título"));
        QCOMPARE(w.document()->sprite().width(), 32);
        QVERIFY(w.isWindowModified());
    }

    void discardReplacesDoc()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        paint(*w.document(), {1, 1}, {2, 2});
        QVERIFY(w.newSprite(NewSpriteOptions{16, 16, std::nullopt}));
        QCOMPARE(w.document()->sprite().width(), 16);
        QCOMPARE(w.document()->sprite().height(), 16);
        QVERIFY(!w.isWindowModified());
        QCOMPARE(w.canvas()->document(), w.document());
    }

    void saveChoiceWithoutPathAsksForPathAndAddsExtension()
    {
        MainWindow w;
        hook(w, QMessageBox::Save);
        const QString chosen = tmp.filePath(QStringLiteral("b"));
        w.askSavePath = [chosen](const QString&) { return chosen; };
        paint(*w.document(), {1, 1}, {2, 2});
        QVERIFY(w.newSprite(NewSpriteOptions{16, 16, std::nullopt}));
        QVERIFY(QFile::exists(chosen + QStringLiteral(".pxa")));
        QCOMPARE(w.document()->sprite().width(), 16);
    }

    void saveChoiceCancelledAtPathKeepsDoc()
    {
        MainWindow w;
        hook(w, QMessageBox::Save); // askSavePath devolve "" = cancelou
        paint(*w.document(), {1, 1}, {2, 2});
        QVERIFY(!w.newSprite(NewSpriteOptions{16, 16, std::nullopt}));
        QCOMPARE(w.document()->sprite().width(), 32);
        QVERIFY(w.isWindowModified());
    }

    void closeAsksWhenModified()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        w.show();
        paint(*w.document(), {1, 1}, {2, 2});
        QVERIFY(!w.close());
        QCOMPARE(asked, 1);
        QCOMPARE(askedName, QStringLiteral("Sem título"));
        QVERIFY(w.isVisible());
    }

    void closeWithoutChangesDoesNotAsk()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        w.show();
        QVERIFY(w.close());
        QCOMPARE(asked, 0);
    }

    void swapColorsWithX()
    {
        MainWindow w;
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QCOMPARE(w.swatches()->primary(), qRgba(0xf2, 0xa4, 0x3c, 255));
        QCOMPARE(w.swatches()->secondary(), qRgba(0, 0, 0, 255));
        QTest::keyClick(&w, Qt::Key_X);
        QCOMPARE(w.swatches()->primary(), qRgba(0, 0, 0, 255));
        QCOMPARE(w.swatches()->secondary(), qRgba(0xf2, 0xa4, 0x3c, 255));
    }

    void toolShortcuts()
    {
        MainWindow w;
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QCOMPARE(w.canvas()->tool(), Tool::Pencil);
        QTest::keyClick(&w, Qt::Key_E);
        QCOMPARE(w.canvas()->tool(), Tool::Eraser);
        QTest::keyClick(&w, Qt::Key_B);
        QCOMPARE(w.canvas()->tool(), Tool::Pencil);
    }

    void shortcutsMatchSpecOnEveryPlatform()
    {
        // Sequências explícitas: as StandardKey mudam por sistema (no Windows, Redo já é
        // Ctrl+Y e "Salvar como" não tem atalho).
        MainWindow w;
        auto shortcuts = [&](const QString& prefix) {
            for (QAction* a : w.findChildren<QAction*>())
                if (a->text() == prefix || a->text().startsWith(prefix + QLatin1Char(' ')))
                    return a->shortcuts();
            return QList<QKeySequence>{};
        };
        using KS = QList<QKeySequence>;
        QCOMPARE(shortcuts("Novo…"), KS{QKeySequence(Qt::CTRL | Qt::Key_N)});
        QCOMPARE(shortcuts("Abrir…"), KS{QKeySequence(Qt::CTRL | Qt::Key_O)});
        QCOMPARE(shortcuts("Salvar"), KS{QKeySequence(Qt::CTRL | Qt::Key_S)});
        QCOMPARE(shortcuts("Salvar como…"), KS{QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S)});
        QCOMPARE(shortcuts("Desfazer"), KS{QKeySequence(Qt::CTRL | Qt::Key_Z)});
        QCOMPARE(shortcuts("Refazer"),
                 (KS{QKeySequence(Qt::CTRL | Qt::Key_Y), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)}));
        QCOMPARE(shortcuts("Ajustar à janela"), KS{QKeySequence(Qt::CTRL | Qt::Key_0)});
        QCOMPARE(shortcuts("100%"), KS{QKeySequence(Qt::CTRL | Qt::Key_1)});
        QCOMPARE(shortcuts("Lápis"), KS{QKeySequence(Qt::Key_B)});
        QCOMPARE(shortcuts("Borracha"), KS{QKeySequence(Qt::Key_E)});
        QCOMPARE(shortcuts("Trocar cores"), KS{QKeySequence(Qt::Key_X)});
        QCOMPARE(shortcuts("Balde"), KS{QKeySequence(Qt::Key_G)});
        QCOMPARE(shortcuts("Linha"), KS{QKeySequence(Qt::Key_L)});
        QCOMPARE(shortcuts("Retângulo"), KS{QKeySequence(Qt::Key_U)});
        QCOMPARE(shortcuts("Elipse"), KS{QKeySequence(Qt::SHIFT | Qt::Key_U)});
        QCOMPARE(shortcuts("Seleção"), KS{QKeySequence(Qt::Key_M)});
        QCOMPARE(shortcuts("Mover"), KS{QKeySequence(Qt::Key_V)});
        QCOMPARE(shortcuts("Conta-gotas"), KS{QKeySequence(Qt::Key_I)});
        QCOMPARE(shortcuts("Recortar"), KS{QKeySequence(Qt::CTRL | Qt::Key_X)});
        QCOMPARE(shortcuts("Copiar"), KS{QKeySequence(Qt::CTRL | Qt::Key_C)});
        QCOMPARE(shortcuts("Colar"), KS{QKeySequence(Qt::CTRL | Qt::Key_V)});
        QCOMPARE(shortcuts("Apagar"), KS{QKeySequence(Qt::Key_Delete)});
        QCOMPARE(shortcuts("Selecionar tudo"), KS{QKeySequence(Qt::CTRL | Qt::Key_A)});
        QCOMPARE(shortcuts("Desmarcar"), KS{QKeySequence(Qt::CTRL | Qt::Key_D)});
        QCOMPARE(shortcuts("Espelhar horizontal"), KS{QKeySequence(Qt::SHIFT | Qt::Key_H)});
        QCOMPARE(shortcuts("Espelhar vertical"), KS{QKeySequence(Qt::SHIFT | Qt::Key_V)});
        QCOMPARE(shortcuts("Quadro anterior"), KS{QKeySequence(Qt::Key_Comma)});
        QCOMPARE(shortcuts("Próximo quadro"), KS{QKeySequence(Qt::Key_Period)});
        QCOMPARE(shortcuts("Tocar/Pausar"), (KS{QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)}));
    }

    void toolActionsDriveCanvasAndFollowIt()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        QTest::keyClick(&w, Qt::Key_G);
        QCOMPARE(w.canvas()->tool(), Tool::Bucket);
        QTest::keyClick(&w, Qt::Key_U, Qt::ShiftModifier);
        QCOMPARE(w.canvas()->tool(), Tool::Ellipse);
        QTest::keyClick(&w, Qt::Key_I);
        QCOMPARE(w.canvas()->tool(), Tool::Eyedropper);
        QImage img(2, 2, QImage::Format_ARGB32);
        img.fill(qRgba(255, 0, 0, 255));
        w.canvas()->pasteImage(img);
        QCOMPARE(w.canvas()->tool(), Tool::Move);
        QVERIFY(findAction(&w, QStringLiteral("Mover"))->isChecked());
    }

    void docksAndToolbarExist()
    {
        MainWindow w;
        const std::pair<const char*, const char*> docks[] = {
            {"paletteDock", "Paleta"}, {"layersDock", "Camadas"}, {"toolOptionsDock", "Pincel"}};
        for (const auto& [name, title] : docks) {
            auto* dock = w.findChild<QDockWidget*>(QLatin1String(name));
            QVERIFY2(dock, name);
            QCOMPARE(dock->windowTitle(), QString::fromUtf8(title));
            QCOMPARE(w.dockWidgetArea(dock), Qt::RightDockWidgetArea);
            QVERIFY(dock->features().testFlags(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable
                                               | QDockWidget::DockWidgetFloatable));
            QVERIFY(findAction(&w, QString::fromUtf8(title)));
        }
        auto* tools = w.findChild<QToolBar*>(QStringLiteral("toolsToolBar"));
        QVERIFY(tools);
        QCOMPARE(w.toolBarArea(tools), Qt::LeftToolBarArea);
        QCOMPARE(tools->windowTitle(), QStringLiteral("Ferramentas"));
        QVERIFY(w.palettePanel() && w.layersPanel() && w.toolOptionsPanel());
    }

    void layoutPersistsBetweenSessions()
    {
        {
            MainWindow w;
            hook(w, QMessageBox::Discard);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            w.findChild<QDockWidget*>(QStringLiteral("layersDock"))->hide();
            QVERIFY(w.close());
        }
        MainWindow w2;
        w2.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w2));
        QVERIFY(w2.findChild<QDockWidget*>(QStringLiteral("layersDock"))->isHidden());
        QVERIFY(!w2.findChild<QDockWidget*>(QStringLiteral("paletteDock"))->isHidden());
    }

    void copyPasteRoundTrip()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        paint(*w.document(), {1, 1}, {1, 1});
        findAction(&w, QStringLiteral("Selecionar tudo"))->trigger();
        QCOMPARE(w.document()->selection(), QRect(0, 0, 32, 32));
        findAction(&w, QStringLiteral("Copiar"))->trigger();
        QCOMPARE(QGuiApplication::clipboard()->image().size(), QSize(32, 32));
        findAction(&w, QStringLiteral("Desmarcar"))->trigger();
        QVERIFY(w.document()->selection().isEmpty());
        findAction(&w, QStringLiteral("Apagar"))->trigger(); // sem seleção: a camada inteira
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(1, 1), 0u);
        findAction(&w, QStringLiteral("Colar"))->trigger();
        QVERIFY(w.canvas()->hasFloating());
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(!w.canvas()->hasFloating());
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(1, 1), qRgba(255, 0, 0, 255));
        QCOMPARE(w.document()->undoStack().count(), 3);
        QCOMPARE(w.document()->undoStack().text(2), QStringLiteral("Colar"));
    }

    void cutPutsImageOnClipboard()
    {
        MainWindow w;
        paint(*w.document(), {2, 2}, {2, 2});
        w.document()->setSelection(QRect(2, 2, 3, 3));
        findAction(&w, QStringLiteral("Recortar"))->trigger();
        QCOMPARE(QGuiApplication::clipboard()->image().size(), QSize(3, 3));
        QCOMPARE(QGuiApplication::clipboard()->image().pixel(0, 0), qRgba(255, 0, 0, 255));
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(2, 2), 0u);
        QCOMPARE(w.document()->undoStack().text(1), QStringLiteral("Recortar"));
    }

    void undoWhileFloatingCancelsIt()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        floatPixelTo44(w);
        QVERIFY(w.canvas()->hasFloating());
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(4, 4), qRgba(255, 0, 0, 255));
        undoAction(&w)->trigger();
        QVERIFY(!w.canvas()->hasFloating());
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(1, 1), qRgba(255, 0, 0, 255));
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(4, 4), 0u);
        QCOMPARE(w.document()->undoStack().count(), 1);
        QCOMPARE(w.document()->undoStack().index(), 1);
    }

    void undoEnabledWhileFloating()
    {
        MainWindow w;
        QAction* undo = undoAction(&w);
        QVERIFY(undo && !undo->isEnabled());
        QImage img(2, 2, QImage::Format_ARGB32);
        img.fill(qRgba(0, 255, 0, 255));
        w.canvas()->pasteImage(img);
        QVERIFY(undo->isEnabled());
        undo->trigger();
        QVERIFY(!w.canvas()->hasFloating());
        QVERIFY(!undo->isEnabled());
        QCOMPARE(w.document()->undoStack().count(), 0);
    }

    void undoMidStrokeFinishesThenUndoes()
    {
        // Ctrl+Z no meio de um traço: o traço termina (vira um passo) e é esse passo que se desfaz.
        MainWindow w;
        QVERIFY(showActive(w));
        paint(*w.document(), {1, 1}, {1, 1});
        QTest::mousePress(w.canvas(), Qt::LeftButton, {}, at(w, {6, 6}));
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(6, 6), qRgba(0xf2, 0xa4, 0x3c, 255));
        undoAction(&w)->trigger();
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(6, 6), 0u);
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(1, 1), qRgba(255, 0, 0, 255));
        QCOMPARE(w.document()->undoStack().count(), 2);
        QCOMPARE(w.document()->undoStack().index(), 1);
        QTest::mouseMove(w.canvas(), at(w, {8, 6}));
        QTest::mouseRelease(w.canvas(), Qt::LeftButton, {}, at(w, {8, 6}));
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(8, 6), 0u);
    }

    void undoRedoTextsFollowStack()
    {
        MainWindow w;
        paint(*w.document(), {1, 1}, {1, 1});
        QCOMPARE(undoAction(&w)->text(), QStringLiteral("Desfazer Pintar"));
        undoAction(&w)->trigger();
        QAction* redo = findAction(&w, QStringLiteral("Refazer Pintar"));
        QVERIFY(redo && redo->isEnabled());
        redo->trigger();
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(1, 1), qRgba(255, 0, 0, 255));
    }

    void saveCommitsFloating()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        QVERIFY(showActive(w));
        floatPixelTo44(w);
        const QString path = tmp.filePath(QStringLiteral("solto.pxa"));
        QVERIFY(w.saveTo(path));
        QVERIFY(!w.canvas()->hasFloating());
        QVERIFY(!w.isWindowModified());
        auto sprite = loadPxa(path, nullptr);
        QVERIFY(sprite);
        QCOMPARE(sprite->cel(0, 0).pixel(4, 4), qRgba(255, 0, 0, 255));
        QCOMPARE(sprite->cel(0, 0).pixel(1, 1), 0u);
    }

    void closeCommitsFloatingAndAsks()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        QVERIFY(showActive(w));
        QImage img(1, 1, QImage::Format_ARGB32);
        img.fill(qRgba(0, 255, 0, 255));
        w.canvas()->pasteImage(img);
        QVERIFY(!w.close());
        QCOMPARE(asked, 1);
        QVERIFY(!w.canvas()->hasFloating());
    }

    void eyedropperAndPaletteSetSwatches()
    {
        MainWindow w;
        w.show(); // clicar em botões de painel precisa do layout montado
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QRgb R = qRgba(255, 0, 0, 255), B = qRgba(0, 0, 255, 255);
        emit w.canvas()->colorPicked(B, false);
        QCOMPARE(w.swatches()->secondary(), B);
        emit w.palettePanel()->colorClicked(R, true);
        QCOMPARE(w.swatches()->primary(), R);
        // A primária é a cor que "Adicionar" acrescenta à paleta.
        QTest::mouseClick(w.palettePanel()->findChild<QPushButton*>(QStringLiteral("addColorButton")),
                          Qt::LeftButton);
        QCOMPARE(w.document()->sprite().palette().colors().last(), R);
    }

    void layerPanelDrivesCanvas()
    {
        MainWindow w;
        w.show(); // clicar em botões de painel precisa do layout montado
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QTest::mouseClick(w.layersPanel()->findChild<QPushButton*>(QStringLiteral("addLayerButton")),
                          Qt::LeftButton);
        QCOMPARE(w.document()->sprite().layerCount(), 2);
        QCOMPARE(w.canvas()->currentLayer(), 1);
        undoAction(&w)->trigger();
        QCOMPARE(w.canvas()->currentLayer(), 0);
    }

    void flipActionMirrorsLayer()
    {
        MainWindow w;
        paint(*w.document(), {0, 0}, {0, 0});
        findAction(&w, QStringLiteral("Espelhar horizontal"))->trigger();
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(31, 0), qRgba(255, 0, 0, 255));
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(0, 0), 0u);
        QCOMPARE(w.document()->undoStack().count(), 2);
        findAction(&w, QStringLiteral("Girar 90° horário"))->trigger();
        QCOMPARE(w.document()->undoStack().count(), 3);
    }

    void customGridMenu()
    {
        MainWindow w;
        findAction(&w, QStringLiteral("16×16"))->trigger();
        QCOMPARE(w.canvas()->customGrid(), 16);
        QVERIFY(findAction(&w, QStringLiteral("16×16"))->isChecked());
        findAction(&w, QStringLiteral("Desligada"))->trigger();
        QCOMPARE(w.canvas()->customGrid(), 0);
    }

    void brushPanelDrivesCanvas()
    {
        MainWindow w;
        w.toolOptionsPanel()->findChild<QSpinBox*>(QStringLiteral("sizeSpin"))->setValue(4);
        QCOMPARE(w.canvas()->toolOptions().brush.size, 4);
    }

    void newDocumentReachesPanels()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QTest::mouseClick(w.layersPanel()->findChild<QPushButton*>(QStringLiteral("addLayerButton")),
                          Qt::LeftButton);
        QVERIFY(w.newSprite(NewSpriteOptions{16, 8, std::nullopt}));
        QCOMPARE(w.layersPanel()->currentLayer(), 0);
        QCOMPARE(w.canvas()->currentLayer(), 0);
        QCOMPARE(w.layersPanel()->findChild<QListWidget*>(QStringLiteral("layerList"))->count(), 1);
        QVERIFY(w.palettePanel()->cellRect(0).isValid());
        QCOMPARE(w.canvas()->toolOptions().symmetry.axisX2, 16);
        QCOMPARE(w.canvas()->toolOptions().symmetry.axisY2, 8);
    }

    void canvasHasFocusOnStart()
    {
        // Espaço+arrastar só faz pan se o canvas tiver o foco; senão pinta ou aperta um botão.
        MainWindow w;
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(w.canvas()));
    }

    void gridActionTogglesCanvasGrid()
    {
        MainWindow w;
        QAction* grid = findAction(&w, QStringLiteral("Grade de pixel"));
        QVERIFY(grid && grid->isCheckable() && grid->isChecked());
        grid->trigger();
        QVERIFY(!w.canvas()->gridVisible());
    }

    void undoActionRevertsStroke()
    {
        MainWindow w;
        paint(*w.document(), {4, 4}, {4, 4});
        QAction* undo = nullptr;
        for (QAction* a : w.findChildren<QAction*>())
            if (a->text().startsWith(QStringLiteral("Desfazer")))
                undo = a;
        QVERIFY(undo && undo->isEnabled());
        undo->trigger();
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(4, 4), 0u);
    }

    void statusBarShowsSizeZoomAndPosition()
    {
        MainWindow w;
        auto* size = w.findChild<QLabel*>(QStringLiteral("sizeLabel"));
        auto* zoom = w.findChild<QLabel*>(QStringLiteral("zoomLabel"));
        auto* pos = w.findChild<QLabel*>(QStringLiteral("positionLabel"));
        QVERIFY(size && zoom && pos);
        QCOMPARE(size->text(), QStringLiteral("32×32 px"));
        w.canvas()->zoomTo100();
        QCOMPARE(zoom->text(), QStringLiteral("Zoom 100%"));
        w.canvas()->zoomIn();
        QCOMPARE(zoom->text(), QStringLiteral("Zoom 200%"));
        emit w.canvas()->hoverPixelChanged(QPoint(3, 4), true);
        QCOMPARE(pos->text(), QStringLiteral("x 3, y 4"));
        emit w.canvas()->hoverPixelChanged(QPoint(-1, 4), false);
        QCOMPARE(pos->text(), QString());
        QVERIFY(w.newSprite(NewSpriteOptions{64, 48, std::nullopt}));
        QCOMPARE(size->text(), QStringLiteral("64×48 px"));
    }

    void docksAtBottom()
    {
        MainWindow w;
        auto* timeline = w.findChild<QDockWidget*>(QStringLiteral("timelineDock"));
        auto* preview = w.findChild<QDockWidget*>(QStringLiteral("previewDock"));
        QVERIFY(timeline && preview);
        QCOMPARE(timeline->windowTitle(), QStringLiteral("Quadros"));
        QCOMPARE(preview->windowTitle(), QStringLiteral("Prévia"));
        QCOMPARE(w.dockWidgetArea(timeline), Qt::BottomDockWidgetArea);
        QCOMPARE(w.dockWidgetArea(preview), Qt::BottomDockWidgetArea);
        QVERIFY(w.timelinePanel() && w.previewPanel());
        QCOMPARE(w.previewPanel()->document(), w.document());
    }

    void nextPrevWrapAndDriveCanvas()
    {
        MainWindow w;
        addTwoFrames(w);
        QCOMPARE(w.document()->sprite().frameCount(), 3);
        QCOMPARE(w.timelinePanel()->currentFrame(), 2);
        QCOMPARE(w.canvas()->currentFrame(), 2);
        auto* label = w.findChild<QLabel*>(QStringLiteral("frameLabel"));
        QVERIFY(label);
        QCOMPARE(label->text(), QStringLiteral("Quadro 3/3"));
        findAction(&w, QStringLiteral("Próximo quadro"))->trigger();
        QCOMPARE(w.canvas()->currentFrame(), 0);
        QCOMPARE(w.timelinePanel()->currentFrame(), 0);
        QCOMPARE(label->text(), QStringLiteral("Quadro 1/3"));
        findAction(&w, QStringLiteral("Quadro anterior"))->trigger();
        QCOMPARE(w.canvas()->currentFrame(), 2);
        QVERIFY(showActive(w));
        QTest::keyClick(w.canvas(), Qt::Key_Comma);
        QCOMPARE(w.canvas()->currentFrame(), 1);
        QTest::keyClick(w.canvas(), Qt::Key_Period);
        QCOMPARE(w.canvas()->currentFrame(), 2);
    }

    void enterInCanvasTogglesPlayback()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(w.player().isPlaying());
        QVERIFY(w.timelinePanel()->findChild<QPushButton*>(QStringLiteral("playButton"))->isChecked());
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(!w.player().isPlaying());
        auto* grid = w.timelinePanel()->findChild<QWidget*>(QStringLiteral("timelineGrid"));
        grid->setFocus();
        QTest::keyClick(grid, Qt::Key_Enter, Qt::KeypadModifier);
        QVERIFY(w.player().isPlaying());
    }

    void enterInTextFieldDoesNotPlay()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        auto* spin = w.timelinePanel()->findChild<QSpinBox*>(QStringLiteral("durationSpin"));
        spin->setFocus();
        QTest::keyClick(spin, Qt::Key_Return);
        QVERIFY(!w.player().isPlaying());
    }

    void enterWithFloatingCommitsAndDoesNotPlay()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        floatPixelTo44(w);
        QVERIFY(w.canvas()->hasFloating());
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(!w.canvas()->hasFloating());
        QVERIFY(!w.player().isPlaying());
    }

    void playbackMovesEditorFrame()
    {
        MainWindow w;
        qint64 t = 0;
        w.player().clock = [&t] { return t; };
        addTwoFrames(w);
        w.timelinePanel()->setCurrentFrame(0);
        findAction(&w, QStringLiteral("Tocar/Pausar"))->trigger();
        QVERIFY(w.player().isPlaying());
        t = 150;
        w.player().tick();
        QCOMPARE(w.canvas()->currentFrame(), 1);
        QCOMPARE(w.timelinePanel()->currentFrame(), 1);
        t = 250; // o tempo não recomeça quando o player avisa o quadro novo
        w.player().tick();
        QCOMPARE(w.canvas()->currentFrame(), 2);
        QVERIFY(setFrameDuration(*w.document(), {2}, 1000));
        t = 900;
        w.player().tick();
        QCOMPARE(w.canvas()->currentFrame(), 2);
    }

    void drawingPausesPlayback()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        findAction(&w, QStringLiteral("Tocar/Pausar"))->trigger();
        QVERIFY(w.player().isPlaying());
        QTest::mouseClick(w.canvas(), Qt::LeftButton, {}, at(w, {3, 3}));
        QVERIFY(!w.player().isPlaying());
        QVERIFY(!w.timelinePanel()->findChild<QPushButton*>(QStringLiteral("playButton"))->isChecked());
    }

    void deleteFrameWhilePlayingIsSafe()
    {
        MainWindow w;
        addTwoFrames(w);
        findAction(&w, QStringLiteral("Tocar/Pausar"))->trigger();
        w.timelinePanel()->setCurrentFrame(2);
        findAction(&w, QStringLiteral("Apagar quadro"))->trigger();
        QCOMPARE(w.document()->sprite().frameCount(), 2);
        QVERIFY(w.canvas()->currentFrame() < 2);
        QVERIFY(w.timelinePanel()->currentFrame() < 2);
        QVERIFY(w.player().frame() < 2);
        QCOMPARE(w.player().durations().size(), 2);
        w.player().tick();
        w.grab();
        w.document()->undoStack().undo();
        QCOMPARE(w.document()->sprite().frameCount(), 3);
    }

    void frameActionsFollowTimeline()
    {
        MainWindow w;
        paint(*w.document(), {2, 2}, {2, 2});
        findAction(&w, QStringLiteral("Duplicar quadro"))->trigger();
        QCOMPARE(w.document()->sprite().frameCount(), 2);
        QCOMPARE(w.canvas()->currentFrame(), 1);
        QCOMPARE(w.document()->sprite().cel(0, 1).pixel(2, 2), qRgba(255, 0, 0, 255));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Duplicar quadro"));
    }

    void timelineAndLayersShareLayer()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        addLayer(*w.document(), 0);
        auto* grid = w.timelinePanel()->findChild<QWidget*>(QStringLiteral("timelineGrid"));
        QVERIFY(grid);
        w.layersPanel()->setCurrentLayer(0);
        QCOMPARE(w.timelinePanel()->currentLayer(), 0);
        QTest::mouseClick(grid, Qt::LeftButton, {}, w.timelinePanel()->cellRect(1, 0).center());
        QCOMPARE(w.layersPanel()->currentLayer(), 1);
        QCOMPARE(w.canvas()->currentLayer(), 1);
        w.layersPanel()->setCurrentLayer(0);
        QCOMPARE(w.timelinePanel()->currentLayer(), 0);
        QCOMPARE(w.canvas()->currentLayer(), 0);
    }

    void onionMenuMirrorsDocument()
    {
        MainWindow w;
        QAction* onion = findAction(&w, QStringLiteral("Onion skin"));
        QVERIFY(onion && onion->isCheckable() && onion->isChecked());
        onion->trigger();
        QVERIFY(!w.document()->sprite().onion().enabled);
        QVERIFY(!w.timelinePanel()->findChild<QCheckBox*>(QStringLiteral("onionCheck"))->isChecked());
        OnionSettings o = w.document()->sprite().onion();
        o.enabled = true;
        w.document()->setOnion(o);
        QVERIFY(onion->isChecked());
        QCOMPARE(w.document()->undoStack().count(), 0);
    }

    void newDocumentResetsAnimation()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        addTwoFrames(w);
        findAction(&w, QStringLiteral("Tocar/Pausar"))->trigger();
        QVERIFY(w.newSprite(NewSpriteOptions{16, 8, std::nullopt}));
        QVERIFY(!w.player().isPlaying());
        QCOMPARE(w.player().frame(), 0);
        QCOMPARE(w.player().durations().size(), 1);
        QCOMPARE(w.timelinePanel()->currentFrame(), 0);
        QCOMPARE(w.canvas()->currentFrame(), 0);
        QCOMPARE(w.previewPanel()->document(), w.document());
        QCOMPARE(w.findChild<QLabel*>(QStringLiteral("frameLabel"))->text(), QStringLiteral("Quadro 1/1"));
    }

    void screenshot()
    {
        const QString out = qEnvironmentVariable("ARTLAB_SCREENSHOT");
        if (out.isEmpty())
            QSKIP("defina ARTLAB_SCREENSHOT=<arquivo.png> para gerar a captura");
        MainWindow w;
        w.resize(1280, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Document& doc = *w.document();
        paint(doc, {2, 2}, {29, 29}, qRgba(0xf2, 0xa4, 0x3c, 255));
        paint(doc, {2, 29}, {29, 2}, qRgba(0x8b, 0x1e, 0x2d, 255));
        QTest::mouseClick(w.layersPanel()->findChild<QPushButton*>(QStringLiteral("addLayerButton")),
                          Qt::LeftButton);
        {
            StrokeSession s(doc, 1, 0, qRgba(0x5c, 0xc8, 0xff, 200), StrokeSession::Mode::Paint);
            s.addPoint({2, 16});
            s.addPoint({29, 16});
        }
        doc.setSelection(QRect(8, 8, 16, 12));
        w.canvas()->setCustomGrid(8);
        findAction(&w, QStringLiteral("Duplicar quadro"))->trigger();
        findAction(&w, QStringLiteral("Duplicar quadro"))->trigger();
        for (int f = 1; f < 3; ++f) {
            StrokeSession s(doc, 0, f, qRgba(0xe8, 0xe0, 0xd0, 255), StrokeSession::Mode::Paint);
            s.addPoint({4 + 8 * f, 26});
            s.addPoint({4 + 8 * f, 30});
        }
        w.timelinePanel()->setCurrentFrame(1);
        w.canvas()->zoomToFit();
        QVERIFY(w.grab().save(out));
    }
};

QTEST_MAIN(TstMainWindow)
#include "tst_mainwindow.moc"
