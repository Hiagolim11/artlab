#include <QtTest>

#include <QLabel>
#include <QMenuBar>
#include <QTemporaryDir>

#include "CanvasView.h"
#include "ColorSwatches.h"
#include "Document.h"
#include "MainWindow.h"
#include "NewSprite.h"
#include "Sprite.h"
#include "StrokeSession.h"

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
        QCOMPARE(titles, (QStringList{"Arquivo", "Editar", "Ver"}));
        for (const char* t : {"Novo…", "Abrir…", "Salvar", "Salvar como…", "Sair", "Ajustar à janela", "100%",
                              "Grade de pixel", "Lápis", "Borracha"})
            QVERIFY2(findAction(&w, QString::fromUtf8(t)), t);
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
        paint(doc, {2, 16}, {29, 16}, qRgba(0x5c, 0xc8, 0xff, 200));
        w.canvas()->zoomToFit();
        QVERIFY(w.grab().save(out));
    }
};

QTEST_MAIN(TstMainWindow)
#include "tst_mainwindow.moc"
