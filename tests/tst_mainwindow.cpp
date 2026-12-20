#include <QtTest>

#include <QBuffer>
#include <QCheckBox>
#include <QClipboard>
#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
#include <QListWidget>
#include <QMenu>
#include <QPointingDevice>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QRadioButton>

#include <miniz.h>

#include "AnimationPlayer.h"
#include "CanvasOps.h"
#include "CanvasView.h"
#include "ColorSwatches.h"
#include "Document.h"
#include "Export.h"
#include "ExportDialog.h"
#include "FrameOps.h"
#include "Import.h"
#include "ColorRamp.h"
#include "NewSpriteDialog.h"
#include "OutlineDialog.h"
#include "ReplaceColorDialog.h"
#include "RampDialog.h"
#include "Rotate.h"
#include "LayerOps.h"
#include "PaletteVariants.h"
#include "PreviewPanel.h"
#include "LayersPanel.h"
#include "LospecFetcher.h"
#include "MainWindow.h"
#include "NewSprite.h"
#include "PaletteFiles.h"
#include "PaletteOps.h"
#include "PalettePanel.h"
#include "PreferencesDialog.h"
#include "StartupOptions.h"
#include "PreviewPanel.h"
#include "PxaFormat.h"
#include "GodotExport.h"
#include "Tilemap.h"
#include "TilemapOps.h"
#include "TilesetPanel.h"
#include "Outline.h"
#include "Recovery.h"
#include "RegionOps.h"
#include "Shortcuts.h"
#include "Sprite.h"
#include "SpriteSlices.h"
#include "StrokeSession.h"
#include "TagDialog.h"
#include "Tags.h"
#include "ThemeManager.h"
#include "ThemeWidgets.h"
#include "TimelinePanel.h"
#include "ToolOptionsPanel.h"
#include "TouchShell.h"
#include "UiMode.h"
#include "TestHttpServer.h"
#include "TestApiServer.h"
#include "AnimationStudio.h"
#include "ApiKeyStore.h"
#include "PixelLabClient.h"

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

// Sprite de demonstração das capturas: duas diagonais, camada extra, seleção, 3 quadros.
void drawDemo(MainWindow& w)
{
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
}

QAction* undoAction(QWidget* w)
{
    for (QAction* a : w->findChildren<QAction*>())
        if (a->text() == QStringLiteral("Desfazer") || a->text().startsWith(QStringLiteral("Desfazer ")))
            return a;
    return nullptr;
}

// Resposta de uma animação pronta do PixelLab falso: 2 quadros 20×20 com um pixel quase vermelho.
QByteArray studioCompletedJob()
{
    QImage img(20, 20, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    img.setPixel(0, 0, qRgba(240, 20, 10, 255));
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    const QJsonObject frame{{"type", "base64"}, {"base64", QString::fromLatin1(bytes.toBase64())}, {"format", "png"}};
    return QJsonDocument(QJsonObject{{"id", "j1"},
                                     {"status", "completed"},
                                     {"last_response", QJsonObject{{"images", QJsonArray{frame, frame}}}}})
        .toJson(QJsonDocument::Compact);
}
const QByteArray kStudioSubmitted = R"({"background_job_id":"j1","status":"processing"})";
const QByteArray kStudioProcessing = R"({"id":"j1","status":"processing"})";
const QByteArray kStudioBalance = R"({"subscription":{"status":"active","generations":12,"total":40}})";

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

QString writePng(const QString& path, QSize size, QRgb color)
{
    QImage image(size, QImage::Format_ARGB32);
    image.fill(color);
    return image.save(path) ? path : QString();
}

QString recoveryPath(const QString& file)
{
    return RecoverySession::defaultDir() + QLatin1Char('/') + file;
}

// Arquivos de cópia (.pxa/.json) na pasta de recuperação.
QStringList recoveryFiles()
{
    return QDir(RecoverySession::defaultDir()).entryList({QStringLiteral("*.pxa"), QStringLiteral("*.json")}, QDir::Files);
}

// Cópia deixada por uma sessão morta: projeto (ou lixo) + informações, sem trava.
void writeOrphan(const QString& id, const QByteArray& pxa, const QString& original, const QDateTime& saved)
{
    QVERIFY(QDir().mkpath(RecoverySession::defaultDir()));
    QFile project(recoveryPath(id + QStringLiteral(".pxa")));
    QVERIFY(project.open(QIODevice::WriteOnly));
    project.write(pxa);
    project.close();
    const QJsonObject info{{QStringLiteral("version"), 1},
                           {QStringLiteral("original"), original},
                           {QStringLiteral("name"), QFileInfo(original).fileName()},
                           {QStringLiteral("saved"), saved.toUTC().toString(Qt::ISODate)}};
    QFile json(recoveryPath(id + QStringLiteral(".json")));
    QVERIFY(json.open(QIODevice::WriteOnly));
    json.write(QJsonDocument(info).toJson());
}

// .pxa que declara 65 cels de 2048×2048 (acima do limite de pixels), sem os PNGs.
QByteArray hugeProjectZip()
{
    QJsonArray frames, cels;
    for (int i = 0; i < 65; ++i) {
        frames.append(QJsonObject{{"duration", 100}});
        cels.append(QJsonObject{{"layer", 0}, {"frame", i}, {"file", QStringLiteral("cels/0_%1.png").arg(i)}});
    }
    const QJsonObject root{{"format", "artlab-pxa"}, {"version", 1}, {"width", 2048}, {"height", 2048},
                           {"palette", QJsonArray{}},
                           {"layers", QJsonArray{QJsonObject{{"name", "C"}, {"visible", true}, {"locked", false}, {"opacity", 100}}}},
                           {"frames", frames}, {"cels", cels}};
    const QByteArray json = QJsonDocument(root).toJson();
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip, 0, 0))
        return {};
    mz_zip_writer_add_mem(&zip, "project.json", json.constData(), size_t(json.size()), MZ_DEFAULT_COMPRESSION);
    void* buf = nullptr;
    size_t size = 0;
    mz_zip_writer_finalize_heap_archive(&zip, &buf, &size);
    QByteArray out(static_cast<const char*>(buf), qsizetype(size));
    mz_zip_writer_end(&zip);
    return out;
}

// Bytes de um .pxa 4×4 com a cel (0,0) toda na cor dada.
QByteArray pxaBytes(const QString& dir, QRgb color)
{
    auto sprite = Sprite::create(4, 4);
    QImage cel(4, 4, QImage::Format_ARGB32);
    cel.fill(color);
    sprite->setCel(0, 0, cel);
    const QString path = dir + QStringLiteral("/tmp-orfao.pxa");
    QString error;
    if (!savePxa(*sprite, path, &error))
        return {};
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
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
        w.askOpenPaths = [](const QString&, const QString&, bool) { return QStringList(); };
        w.askSaveFile = [](const QString&, const QString&, const QString&) { return QString(); };
        w.askExport = [](const ExportRequest&) { return std::optional<ExportRequest>(); };
        w.askSlice = [](const QImage&) { return std::optional<SliceOptions>(); };
        w.askRestore = [](const RecoveryEntry&) { return QMessageBox::Cancel; };
        w.askOpenLarge = [](const QString&) { return false; };
        w.askTilemapLayer = [](QSize) { return std::optional<QSize>(); };
        w.askTerrain = [](int) { return std::optional<std::pair<QString, QRgb>>(); };
        w.askTilesetImage = [] { return QString(); };
        w.askTileFrames = [](int, const QString&) { return std::optional<int>(); };
    }

    // Tilemap › Nova camada de tilemap com peças do tamanho dado; devolve a camada criada.
    int newTilemapLayer(MainWindow& w, QSize tileSize)
    {
        w.askTilemapLayer = [tileSize](QSize) { return std::optional<QSize>(tileSize); };
        w.findChild<QAction*>(QStringLiteral("tilemap-new-layer"))->trigger();
        return w.canvas()->currentLayer();
    }

    // Exporta pelo menu com o pedido dado (o resto vem do pedido inicial da janela).
    void exportVia(MainWindow& w, ExportKind kind, const QString& path, ExportRequest* initial = nullptr)
    {
        w.askExport = [=](const ExportRequest& in) {
            if (initial)
                *initial = in;
            ExportRequest r = in;
            r.kind = kind;
            r.path = path;
            return std::optional<ExportRequest>(r);
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("ArtLab-teste"));
        QCoreApplication::setApplicationName(QStringLiteral("ArtLab-teste"));
    }
    void init()
    {
        QSettings settings;
        settings.remove(QStringLiteral("janela"));
        settings.remove(QStringLiteral("arquivos"));
        settings.remove(QStringLiteral("aparencia"));
        settings.remove(QStringLiteral("interface"));
        QDir(RecoverySession::defaultDir()).removeRecursively();
        ApiKeyStore(ApiKeyStore::memoryBackend()).forget(); // o cofre de teste é um só no processo
    }

    // ---- Modo toque ----

    static MainWindowOptions touchOptions()
    {
        MainWindowOptions o;
        o.touch = true;
        return o;
    }
    static QPointingDevice* touchScreen()
    {
        static QPointingDevice* device = QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen);
        return device;
    }
    static void showAt(MainWindow& w, QSize size)
    {
        w.resize(size);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QCoreApplication::processEvents();
    }
    static TouchShell* shellOf(MainWindow& w) { return w.findChild<TouchShell*>(QStringLiteral("touch-shell")); }
    static QPoint canvasAt(MainWindow& w, QPoint pixel)
    {
        return w.canvas()->view().pixelRectToWidget(QRect(pixel, QSize(1, 1))).center().toPoint();
    }
    static QRgb pixelAt(MainWindow& w, int x, int y)
    {
        const QImage& cel = w.document()->sprite().cel(0, 0);
        return cel.isNull() ? 0u : cel.pixel(x, y);
    }

    void touchModeHasShellNoDocks()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        QVERIFY(touchUi());
        TouchShell* shell = shellOf(w);
        QVERIFY(shell);
        QCOMPARE(w.centralWidget(), shell);
        for (QDockWidget* d : w.findChildren<QDockWidget*>())
            QVERIFY2(!d->isVisible(), qPrintable(d->objectName()));
        for (QToolBar* t : w.findChildren<QToolBar*>())
            QVERIFY(!t->isVisible());
        QVERIFY(!w.menuBar()->isVisible());
        QVERIFY(!w.statusBar()->isVisible());
        for (QWidget* part : std::initializer_list<QWidget*>{w.canvas(), w.layersPanel(), w.timelinePanel(),
                                                             w.previewPanel(), w.toolOptionsPanel(),
                                                             w.palettePanel(), w.swatches()})
            QVERIFY(shell->isAncestorOf(part));
        QVERIFY(w.canvas()->isVisible());
        QVERIFY(w.canvas()->height() > 200);
    }

    void classicModeUnchanged()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(1280, 800));
        QVERIFY(!touchUi());
        QVERIFY(!shellOf(w));
        QCOMPARE(w.centralWidget(), w.canvas());
        QVERIFY(w.menuBar()->isVisible());
        QVERIFY(w.statusBar()->isVisible());
        int visibleDocks = 0;
        for (QDockWidget* d : w.findChildren<QDockWidget*>())
            visibleDocks += d->isVisible();
        QCOMPARE(visibleDocks, 6);
        // O Tileset fica numa aba atrás de Camadas.
        auto* tileset = w.findChild<QDockWidget*>(QStringLiteral("tilesetDock"));
        QCOMPARE(w.tabifiedDockWidgets(tileset),
                 QList<QDockWidget*>{w.findChild<QDockWidget*>(QStringLiteral("layersDock"))});
    }

    void menuButtonShowsFileMenu()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        auto* menuAction = w.findChild<QAction*>(QStringLiteral("touch-menu-action"));
        auto* menu = w.findChild<QMenu*>(QStringLiteral("touch-menu"));
        QVERIFY(menuAction && menu);
        QStringList titles;
        for (QAction* a : menu->actions())
            if (a->menu())
                titles << a->menu()->title();
        QVERIFY2(titles.contains(QStringLiteral("Arquivo")), qPrintable(titles.join(QLatin1Char(','))));
        QVERIFY(titles.contains(QStringLiteral("Editar")));
        menuAction->trigger();
        QTRY_VERIFY(menu->isVisible());
        QVERIFY(menu->actionGeometry(menu->actions().first()).height() >= 48);
        menu->close();
    }

    void contextBarFollowsSelection()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        TouchShell* shell = shellOf(w);
        QVERIFY(!shell->contextVisible());
        findAction(&w, QStringLiteral("Selecionar tudo"))->trigger();
        QVERIFY(shell->contextVisible());
        findAction(&w, QStringLiteral("Desmarcar"))->trigger();
        QVERIFY(!shell->contextVisible());
    }

    void confirmCancelFloating()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        auto* confirm = w.findChild<QAction*>(QStringLiteral("confirm-floating"));
        auto* cancel = w.findChild<QAction*>(QStringLiteral("cancel-floating"));
        QVERIFY(confirm && cancel);
        QCOMPARE(confirm->text(), QStringLiteral("Confirmar"));
        QCOMPARE(cancel->text(), QStringLiteral("Cancelar"));
        QVERIFY(!confirm->isEnabled());
        QImage red(2, 2, QImage::Format_ARGB32);
        red.fill(qRgba(255, 0, 0, 255));
        w.canvas()->pasteImage(red);
        QVERIFY(confirm->isEnabled() && cancel->isEnabled());
        QVERIFY(shellOf(w)->contextVisible());
        confirm->trigger();
        QVERIFY(!w.canvas()->hasFloating());
        QCOMPARE(pixelAt(w, 0, 0), qRgba(255, 0, 0, 255));
        QVERIFY(!confirm->isEnabled());
        QImage blue(2, 2, QImage::Format_ARGB32);
        blue.fill(qRgba(0, 0, 255, 255));
        w.canvas()->pasteImage(blue);
        QVERIFY(w.canvas()->hasFloating());
        cancel->trigger();
        QVERIFY(!w.canvas()->hasFloating());
        QCOMPARE(pixelAt(w, 0, 0), qRgba(255, 0, 0, 255));
    }

    void twoFingerUndoUndoes()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        QTest::touchEvent(w.canvas(), touchScreen()).press(0, canvasAt(w, {3, 3}));
        QTest::touchEvent(w.canvas(), touchScreen()).release(0, canvasAt(w, {3, 3}));
        QVERIFY(pixelAt(w, 3, 3) != 0u);
        QTest::touchEvent(w.canvas(), touchScreen()).press(0, QPoint(100, 200)).press(1, QPoint(200, 200));
        QTest::touchEvent(w.canvas(), touchScreen()).release(0, QPoint(100, 200)).release(1, QPoint(200, 200));
        QCOMPARE(pixelAt(w, 3, 3), 0u);
        emit w.canvas()->redoRequested();
        QVERIFY(pixelAt(w, 3, 3) != 0u);
    }

    void titleShowsModifiedDot()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        auto* title = w.findChild<QLabel*>(QStringLiteral("touch-title"));
        QVERIFY(title);
        QCOMPARE(title->text(), QStringLiteral("Sem título"));
        paint(*w.document(), {1, 1}, {2, 2});
        QCOMPARE(title->text(), QStringLiteral("Sem título•"));
        w.document()->undoStack().undo();
        QCOMPARE(title->text(), QStringLiteral("Sem título"));
    }

    void backClosesPanelThenAsksToSave()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Cancel);
        showAt(w, QSize(360, 740));
        TouchShell* shell = shellOf(w);
        shell->openPanel(0);
        QTest::keyClick(w.canvas(), Qt::Key_Back);
        QCOMPARE(shell->openPanelIndex(), -1);
        QVERIFY(w.isVisible());
        QCOMPARE(asked, 0);
        paint(*w.document(), {1, 1}, {2, 2});
        QTest::keyClick(w.canvas(), Qt::Key_Back);
        QCOMPARE(asked, 1);
        QVERIFY(w.isVisible()); // Cancelar: continua aberta
    }

    void backClosesMenu()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Cancel);
        showAt(w, QSize(360, 740));
        auto* menu = w.findChild<QMenu*>(QStringLiteral("touch-menu"));
        w.findChild<QAction*>(QStringLiteral("touch-menu-action"))->trigger();
        QTRY_VERIFY(menu->isVisible());
        QTest::keyClick(menu, Qt::Key_Back);
        QTRY_VERIFY(!menu->isVisible());
        QVERIFY(w.isVisible());
        QCOMPARE(asked, 0);
    }

    void rotateDuringStrokeKeepsStroke()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        QTest::touchEvent(w.canvas(), touchScreen()).press(0, canvasAt(w, {2, 2}));
        QTest::touchEvent(w.canvas(), touchScreen()).move(0, canvasAt(w, {4, 2}));
        w.resize(740, 360);
        QCoreApplication::processEvents();
        QCOMPARE(shellOf(w)->currentLayout(), TouchLayout::Landscape);
        QTest::touchEvent(w.canvas(), touchScreen()).move(0, canvasAt(w, {6, 2}));
        QTest::touchEvent(w.canvas(), touchScreen()).release(0, canvasAt(w, {6, 2}));
        QCOMPARE(w.document()->undoStack().count(), 1);
        QVERIFY(pixelAt(w, 2, 2) != 0u);
        QVERIFY(pixelAt(w, 4, 2) != 0u);
        QVERIFY(pixelAt(w, 6, 2) != 0u);
    }

    void penOnlyAppliedFromSettings()
    {
        savePenOnly(true);
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 740));
        QVERIFY(w.canvas()->penOnly());
        const QPointF offset = w.canvas()->view().offset();
        QTest::touchEvent(w.canvas(), touchScreen()).press(0, canvasAt(w, {2, 2}));
        QTest::touchEvent(w.canvas(), touchScreen()).move(0, canvasAt(w, {6, 6}));
        QTest::touchEvent(w.canvas(), touchScreen()).release(0, canvasAt(w, {6, 6}));
        QVERIFY(w.canvas()->view().offset() != offset);
        QCOMPARE(w.document()->undoStack().count(), 0);
        // Preferências aplicam na hora.
        w.execPreferences = [](PreferencesDialog& d) {
            d.findChild<QCheckBox*>(QStringLiteral("pen-only"))->setChecked(false);
            d.accept();
            return int(QDialog::Accepted);
        };
        findAction(&w, QStringLiteral("Preferências…"))->trigger();
        QVERIFY(!w.canvas()->penOnly());
    }

    void touchPanelsAreTouchSized()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(1280, 800));
        TouchShell* shell = shellOf(w);
        QWidget* panels[] = {w.layersPanel(), w.timelinePanel(), w.previewPanel(), w.toolOptionsPanel(),
                             w.tilesetPanel()};
        for (int i = 0; i < 5; ++i) {
            shell->openPanel(i);
            QCoreApplication::processEvents();
            QVERIFY(panels[i]->isVisible());
            for (QAbstractButton* b : panels[i]->findChildren<QAbstractButton*>())
                if (b->isVisible())
                    QVERIFY2(b->height() >= 48, qPrintable(QStringLiteral("%1 \"%2\": %3").arg(
                        panels[i]->metaObject()->className(), b->text()).arg(b->height())));
        }
        QVERIFY(w.timelinePanel()->cellRect(0, 0).height() >= 48);
        // A paleta é uma grade densa: células menores que um botão, para caber mais cores.
        QCOMPARE(w.palettePanel()->cellRect(0).height(), kTouchPaletteCell);
        auto* list = w.layersPanel()->findChild<QListWidget*>();
        QVERIFY(list && list->count() > 0);
        QVERIFY(list->visualItemRect(list->item(0)).height() >= 48);
        for (QAbstractButton* b : w.palettePanel()->findChildren<QAbstractButton*>())
            QVERIFY(b->height() >= kTouchPaletteCell);
    }

    void phonePaletteStripShowsEverything()
    {
        MainWindow w(nullptr, touchOptions());
        hook(w, QMessageBox::Discard);
        showAt(w, QSize(360, 780));
        QWidget* strip = w.findChild<QWidget*>(QStringLiteral("touch-palette"));
        QVERIFY(strip);
        const QRect stripRect(strip->mapTo(&w, QPoint(0, 0)), strip->size());
        const auto rectIn = [&](QWidget* widget) { return QRect(widget->mapTo(&w, QPoint(0, 0)), widget->size()); };
        // Botões + e − e as cores atuais inteiros dentro da faixa (nada escondido embaixo ou ao lado).
        for (const char* name : {"addColorButton", "removeColorButton"}) {
            auto* b = w.palettePanel()->findChild<QPushButton*>(QLatin1String(name));
            QVERIFY(b && b->isVisible());
            QVERIFY2(stripRect.contains(rectIn(b)), name);
            QVERIFY(b->height() >= kTouchPaletteCell);
        }
        QVERIFY(stripRect.contains(rectIn(w.swatches())));
        // Pelo menos 10 cores à vista na faixa (duas linhas).
        QWidget* grid = w.palettePanel()->findChild<QWidget*>(QStringLiteral("paletteGrid"));
        QVERIFY(grid);
        const QRect viewport = rectIn(grid->parentWidget()) & stripRect;
        int visible = 0;
        for (int i = 0; w.palettePanel()->cellRect(i).isValid(); ++i) {
            const QRect cell = w.palettePanel()->cellRect(i).translated(grid->mapTo(&w, QPoint(0, 0)));
            if (viewport.contains(cell))
                ++visible;
        }
        QVERIFY2(visible >= 10, qPrintable(QString::number(visible)));
    }

    // ---- Licenças ----

    void licensesActionInHelpMenu()
    {
        MainWindow w;
        auto* licenses = w.findChild<QAction*>(QStringLiteral("licenses"));
        QVERIFY(licenses);
        QCOMPARE(licenses->text(), QStringLiteral("Licenças…"));
    }

    void themeMenuSwitchesAndPersists()
    {
        MainWindow w;
        QCOMPARE(w.themes()->current().id, QStringLiteral("cripta"));
        auto* button = w.findChild<QToolButton*>(QStringLiteral("themeButton"));
        QVERIFY(button);
        QCOMPARE(button->text(), QStringLiteral("Tema: Cripta de Pedra"));
        QAction* grimorio = w.findChild<QAction*>(QStringLiteral("theme-grimorio"));
        QVERIFY(grimorio && grimorio->isCheckable());
        QVERIFY(w.findChild<QAction*>(QStringLiteral("theme-cripta"))->isChecked());
        grimorio->trigger();
        QCOMPARE(w.themes()->current().id, QStringLiteral("grimorio"));
        QCOMPARE(button->text(), QStringLiteral("Tema: Grimório Sangrento"));
        QVERIFY(grimorio->isChecked());
        QVERIFY(!w.findChild<QAction*>(QStringLiteral("theme-cripta"))->isChecked());
        QCOMPARE(QSettings().value(QStringLiteral("aparencia/tema")).toString(), QStringLiteral("grimorio"));
    }

    void themeButtonListsThemes()
    {
        MainWindow w;
        auto* button = w.findChild<QToolButton*>(QStringLiteral("themeButton"));
        QVERIFY(button->menu());
        QStringList texts;
        for (QAction* a : button->menu()->actions())
            texts << a->text();
        QCOMPARE(texts, (QStringList{"Cripta de Pedra", "Grimório Sangrento"}));
        QVERIFY(w.findChild<LogoWidget*>());
    }

    void themeButtonFitsLongerName()
    {
        MainWindow w;
        w.resize(1280, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto* button = w.findChild<QToolButton*>(QStringLiteral("themeButton"));
        QVERIFY(w.themes()->setTheme(QStringLiteral("grimorio")));
        QCoreApplication::processEvents();
        QCOMPARE(button->text(), QStringLiteral("Tema: Grimório Sangrento"));
        QVERIFY(button->isVisible());
        QVERIFY2(button->width() >= button->sizeHint().width(),
                 qPrintable(QStringLiteral("%1 < %2").arg(button->width()).arg(button->sizeHint().width())));
    }

    void effectsMenuSetsLevel()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.themes()->clockRunning());
        QVERIFY(w.findChild<QAction*>(QStringLiteral("effects-completos"))->isChecked());
        QAction* off = w.findChild<QAction*>(QStringLiteral("effects-desligados"));
        QVERIFY(off);
        QCOMPARE(off->text(), QStringLiteral("Desligados"));
        off->trigger();
        QCOMPARE(w.themes()->effectsLevel(), EffectsLevel::Off);
        QVERIFY(!w.themes()->clockRunning());
        QVERIFY(off->isChecked());
        w.findChild<QAction*>(QStringLiteral("effects-reduzidos"))->trigger();
        QCOMPARE(w.themes()->effectsLevel(), EffectsLevel::Reduced);
    }

    void preferencesApplies()
    {
        MainWindow w;
        w.execPreferences = [](PreferencesDialog& d) {
            d.findChild<ThemeCard*>(QStringLiteral("card-grimorio"))->click();
            d.findChild<QRadioButton*>(QStringLiteral("effectsReduced"))->click();
            d.accept();
            return int(QDialog::Accepted);
        };
        QAction* prefs = findAction(&w, QStringLiteral("Preferências…"));
        QVERIFY(prefs);
        QCOMPARE(prefs->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Comma));
        prefs->trigger();
        QCOMPARE(w.themes()->current().id, QStringLiteral("grimorio"));
        QCOMPARE(w.themes()->effectsLevel(), EffectsLevel::Reduced);
        QVERIFY(w.findChild<QAction*>(QStringLiteral("effects-reduzidos"))->isChecked());
    }

    void toolActionsHaveThemeIcons()
    {
        MainWindow w;
        QList<qint64> keys;
        for (const char* name : {"Lápis", "Borracha", "Balde", "Linha", "Retângulo", "Elipse", "Seleção", "Mover",
                                 "Conta-gotas", "Varinha mágica", "Laço", "Degradê"}) {
            QAction* a = findAction(&w, QString::fromUtf8(name));
            QVERIFY2(a && !a->icon().isNull(), name);
            keys << a->icon().cacheKey();
        }
        w.themes()->setTheme(QStringLiteral("grimorio"));
        QVERIFY(findAction(&w, QStringLiteral("Lápis"))->icon().cacheKey() != keys.first());
        auto* tools = w.findChild<QToolBar*>(QStringLiteral("toolsToolBar"));
        QCOMPARE(tools->toolButtonStyle(), Qt::ToolButtonIconOnly);
        QCOMPARE(tools->iconSize(), QSize(32, 32));
    }

    void docksHaveThemedTitleBars()
    {
        MainWindow w;
        const QList<QDockWidget*> docks = w.findChildren<QDockWidget*>();
        QCOMPARE(docks.size(), 6);
        for (QDockWidget* d : docks) {
            QVERIFY2(qobject_cast<DockTitleBar*>(d->titleBarWidget()), qPrintable(d->objectName()));
            QVERIFY(d->widget()->property("artlabPanel").toBool());
        }
    }

    void pulseFollowsActiveTool()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto* overlay = w.findChild<PulseOverlay*>(QStringLiteral("pulseOverlay"));
        QVERIFY(overlay);
        auto* tools = w.findChild<QToolBar*>(QStringLiteral("toolsToolBar"));
        QCOMPARE(overlay->target(), tools->widgetForAction(findAction(&w, QStringLiteral("Lápis"))));
        w.canvas()->setTool(Tool::Eraser);
        QCOMPARE(overlay->target(), tools->widgetForAction(findAction(&w, QStringLiteral("Borracha"))));
    }

    void minimizePausesEffects()
    {
        MainWindow w;
        QVERIFY(!w.themes()->clockRunning()); // antes de aparecer
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.themes()->clockRunning());
        w.setWindowState(Qt::WindowMinimized);
        QTRY_VERIFY(!w.themes()->clockRunning());
        w.setWindowState(Qt::WindowNoState);
        QTRY_VERIFY(w.themes()->clockRunning());
        w.hide();
        QVERIFY(!w.themes()->clockRunning());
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

    void aboutShowsVersionAndLicenses()
    {
        MainWindow w;
        QString title, text;
        w.showAbout = [&](const QString& t, const QString& body) {
            title = t;
            text = body;
        };
        findAction(&w, QStringLiteral("Sobre o ArtLab…"))->trigger();
        QCOMPARE(title, QStringLiteral("Sobre o ArtLab"));
        QVERIFY2(text.startsWith(QStringLiteral("ArtLab " ARTLAB_VERSION "\n")), qPrintable(text));
        for (const QString& part : {QStringLiteral("Editor de pixel art e animação."),
                                    QStringLiteral("Feito com Qt %1 (LGPLv3).").arg(QLatin1String(qVersion())),
                                    QStringLiteral("Fontes Pixelify Sans, Jacquard 24 e Jacquarda Bastarda 9 (SIL Open "
                                                   "Font License 1.1)."),
                                    QStringLiteral("Compressão: miniz (MIT)."),
                                    QStringLiteral("As licenças completas acompanham o programa, na pasta licenses.")})
            QVERIFY2(text.contains(part), qPrintable(part));
    }

    void openFileWithAccentsFromCommandLine()
    {
        QTemporaryDir tmp;
        QVERIFY(QDir(tmp.path()).mkpath(QStringLiteral("João Silva")));
        const QString path = tmp.filePath(QStringLiteral("João Silva/herói.pxa"));
        {
            MainWindow w;
            QVERIFY(w.saveTo(path));
        }
        const StartupOptions o = parseStartupOptions({QStringLiteral("artlab"), path});
        MainWindow w;
        QVERIFY(w.openFile(o.file));
        QCOMPARE(w.windowTitle(), QStringLiteral("herói.pxa[*] — ArtLab"));
    }

    void menusHaveExactTexts()
    {
        MainWindow w;
        QStringList titles;
        for (QAction* a : w.menuBar()->actions())
            titles << a->text();
        QCOMPARE(titles, (QStringList{"Arquivo", "Editar", "Imagem", "Quadro", "Tilemap", "Ver", "Janela", "Ajuda"}));
        for (const char* t : {"Novo…", "Abrir…", "Salvar", "Salvar como…", "Sair", "Ajustar à janela", "100%",
                              "Grade de pixel", "Lápis", "Borracha", "Balde", "Linha", "Retângulo", "Elipse",
                              "Seleção", "Mover", "Conta-gotas", "Desfazer", "Refazer", "Recortar", "Copiar",
                              "Colar", "Apagar", "Selecionar tudo", "Desmarcar", "Espelhar horizontal",
                              "Espelhar vertical", "Girar 90° horário", "Girar 90° anti-horário", "Desligada", "8×8",
                              "16×16", "32×32", "64×64", "Novo quadro", "Duplicar quadro", "Apagar quadro",
                              "Quadro anterior", "Próximo quadro", "Tocar/Pausar", "Onion skin", "Quadros",
                              "Prévia", "Abrir recente", "Importar", "PNG…", "Sequência de PNGs…", "Spritesheet…",
                              "Exportar…", "Importar paleta…", "Exportar paleta…", "Limpar lista",
                              "Nenhum arquivo recente", "Preferências…", "Atalhos de teclado…", "Cripta de Pedra", "Grimório Sangrento",
                              "Completos", "Reduzidos", "Desligados", "Sobre o ArtLab…", "Slices…", "Nova slice da seleção",
                              "Variações de paleta…", "Paleta ligada ao desenho", "Variação de paleta", "Original",
                              "Pincel de peça", "Pincel de terreno", "Nova camada de tilemap…", "Novo terreno…",
                              "Importar tileset…", "Tileset"})
            QVERIFY2(findAction(&w, QString::fromUtf8(t)), t);
        QStringList view;
        for (QAction* a : findAction(&w, QStringLiteral("Ver"))->menu()->actions())
            if (!a->isSeparator())
                view << a->text();
        QCOMPARE(view, (QStringList{"Ajustar à janela", "100%", "Grade de pixel", "Grade personalizada", "Modo ladrilho", "Slices",
                                    "Variação de paleta", "Painéis", "Tema", "Efeitos"}));
        QStringList file;
        for (QAction* a : w.menuBar()->actions().first()->menu()->actions())
            file << (a->isSeparator() ? QStringLiteral("—") : a->text());
        QCOMPARE(file, (QStringList{"Novo…", "Abrir…", "Abrir recente", "Salvar", "Salvar como…", "—", "Importar",
                                    "Exportar…", "—", "Importar paleta…", "Importar paleta do Lospec…",
                                    "Exportar paleta…", "—", "Sair"}));
        QStringList edit;
        for (QAction* a : findAction(&w, QStringLiteral("Editar"))->menu()->actions())
            edit << (a->isSeparator() ? QStringLiteral("—") : a->text());
        QCOMPARE(edit, (QStringList{"Desfazer", "Refazer", "—", "Recortar", "Copiar", "Colar", "Apagar", "—",
                                    "Selecionar tudo", "Desmarcar", "Inverter seleção", "Novo pincel da seleção",
                                    "Nova slice da seleção", "—",
                                    "Preferências…", "Atalhos de teclado…"}));
        QStringList importItems;
        for (QAction* a : findAction(&w, QStringLiteral("Importar"))->menu()->actions())
            importItems << a->text();
        QCOMPARE(importItems, (QStringList{"PNG…", "Sequência de PNGs…", "Spritesheet…", "Imagem de referência…"}));
    }

    void variantsMenuFollowsDocument()
    {
        MainWindow w;
        auto* edit = w.findChild<QAction*>(QStringLiteral("palette-variants"));
        QVERIFY(edit);
        QCOMPARE(edit->text(), QStringLiteral("Variações de paleta…"));
        auto* menu = w.findChild<QMenu*>(QStringLiteral("variant-menu"));
        QVERIFY(menu);
        QCOMPARE(menu->title(), QStringLiteral("Variação de paleta"));
        const auto items = [&] {
            QStringList out;
            for (QAction* a : menu->actions())
                out << a->text();
            return out;
        };
        QCOMPARE(items(), QStringList{QStringLiteral("Original")});
        QVERIFY(menu->actions().first()->isChecked());

        int seenCurrent = -2;
        w.askPaletteVariants = [&](const std::vector<PaletteVariant>& variants, int current) {
            seenCurrent = current;
            std::vector<PaletteVariant> out = variants;
            out.push_back(PaletteVariant{QStringLiteral("Fogo"), {}});
            out.push_back(PaletteVariant{QStringLiteral("Gelo"), {}});
            return std::optional<std::vector<PaletteVariant>>(out);
        };
        edit->trigger();
        QCOMPARE(seenCurrent, -1);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Variações de paleta"));
        QCOMPARE(items(), (QStringList{QStringLiteral("Original"), QStringLiteral("Fogo"), QStringLiteral("Gelo")}));

        menu->actions().at(2)->trigger();
        QVERIFY(menu->actions().at(2)->isChecked());
        QVERIFY(!menu->actions().first()->isChecked());
        QCOMPARE(w.canvas()->paletteVariant(), 1);
        QCOMPARE(w.previewPanel()->paletteVariant(), 1);
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("Vendo a variação \"Gelo\". A pintura usa as cores reais."));
        edit->trigger();
        QCOMPARE(seenCurrent, 1); // o diálogo abre na variação vista

        w.document()->undoStack().undo();
        w.document()->undoStack().undo();
        QCOMPARE(items(), QStringList{QStringLiteral("Original")});
        QVERIFY(menu->actions().first()->isChecked());
        QCOMPARE(w.canvas()->paletteVariant(), -1);
        QCOMPARE(w.previewPanel()->paletteVariant(), -1);
    }

    void paletteLinkedToggleIsUndoable()
    {
        MainWindow w;
        auto* linked = w.findChild<QAction*>(QStringLiteral("palette-linked"));
        QVERIFY(linked);
        QCOMPARE(linked->text(), QStringLiteral("Paleta ligada ao desenho"));
        QVERIFY(linked->isCheckable());
        QVERIFY(!linked->isChecked());
        linked->trigger();
        QVERIFY(linked->isChecked());
        QVERIFY(w.document()->sprite().paletteLinked());
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Paleta ligada ao desenho"));
        w.document()->undoStack().undo();
        QVERIFY(!linked->isChecked());
        QVERIFY(!w.document()->sprite().paletteLinked());
        w.document()->undoStack().redo();
        QVERIFY(linked->isChecked());
    }

    void exportEachVariantWritesFiles()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        const QRgb red = qRgba(255, 0, 0, 255);
        const QRgb green = qRgba(0, 255, 0, 255);
        const QRgb blue = qRgba(0, 0, 255, 255);
        w.document()->sprite().ensureCel(0, 0).setPixel(0, 0, red);
        w.document()->sprite().paletteVariants() = {PaletteVariant{QStringLiteral("a"), {{red, green}}},
                                                    PaletteVariant{QStringLiteral("b"), {{red, blue}}}};
        const QString base = out.filePath(QStringLiteral("x.png"));
        w.askExport = [&](const ExportRequest& in) {
            ExportRequest r = in;
            r.kind = ExportKind::Spritesheet;
            r.path = base;
            r.variant = kExportEachVariant;
            return std::optional<ExportRequest>(r);
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QCOMPARE(QImage(base).pixel(0, 0), red);
        QCOMPARE(QImage(out.filePath(QStringLiteral("x_a.png"))).pixel(0, 0), green);
        QCOMPARE(QImage(out.filePath(QStringLiteral("x_b.png"))).pixel(0, 0), blue);
        QVERIFY(QFile::exists(out.filePath(QStringLiteral("x_b.json"))));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Exportado: 3 arquivos (x.png … x_b.png)"));

        w.document()->sprite().tags() = {FrameTag{QStringLiteral("andar"), 0, 0}};
        w.askExport = [&](const ExportRequest& in) {
            ExportRequest r = in;
            r.path = base;
            r.tag = kExportEachTag;
            r.variant = kExportEachVariant;
            return std::optional<ExportRequest>(r);
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QCOMPARE(QImage(out.filePath(QStringLiteral("x_andar.png"))).pixel(0, 0), red);
        QCOMPARE(QImage(out.filePath(QStringLiteral("x_a_andar.png"))).pixel(0, 0), green);
        QCOMPARE(QImage(out.filePath(QStringLiteral("x_b_andar.png"))).pixel(0, 0), blue);
    }

    // ---- Tilemap ----

    void tilemapMenuCreatesLayer()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QStringList tilemap;
        for (QAction* a : findAction(&w, QStringLiteral("Tilemap"))->menu()->actions())
            tilemap << (a->isSeparator() ? QStringLiteral("—") : a->text());
        QCOMPARE(tilemap, (QStringList{"Nova camada de tilemap…", "—", "Novo terreno…", "Importar tileset…"}));
        auto* newLayer = w.findChild<QAction*>(QStringLiteral("tilemap-new-layer"));
        QVERIFY(newLayer);
        QSize locked(-5, -5);
        w.askTilemapLayer = [&](QSize l) {
            locked = l;
            return std::optional<QSize>(QSize(16, 16));
        };
        newLayer->trigger();
        QVERIFY(!locked.isValid()); // sem peças, o tamanho é livre
        const Sprite& s = w.document()->sprite();
        QCOMPARE(s.layerCount(), 2);
        QCOMPARE(w.canvas()->currentLayer(), 1);
        QCOMPARE(w.layersPanel()->currentLayer(), 1);
        QVERIFY(s.layer(1).isTilemap());
        QCOMPARE(s.layer(1).name, QStringLiteral("Tilemap 1"));
        QCOMPARE(s.tileset().tileSize, QSize(16, 16));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Nova camada de tilemap"));
        auto* dock = w.findChild<QDockWidget*>(QStringLiteral("tilesetDock"));
        QVERIFY(dock);
        QCOMPARE(dock->findChild<QListWidget*>(QStringLiteral("tileList"))->count(), 0);
        QVERIFY(!dock->isHidden());

        w.askTilemapLayer = [](QSize) { return std::optional<QSize>(); }; // cancelou
        newLayer->trigger();
        QCOMPARE(s.layerCount(), 2);

        QCOMPARE(addTile(*w.document()), 0);
        w.askTilemapLayer = [&](QSize l) {
            locked = l;
            return std::optional<QSize>(l);
        };
        newLayer->trigger();
        QCOMPARE(locked, QSize(16, 16)); // com peças, o diálogo mostra o tamanho delas travado
        QCOMPARE(s.layerCount(), 3);
        QCOMPARE(s.layer(2).name, QStringLiteral("Tilemap 2"));
        QCOMPARE(dock->findChild<QListWidget*>(QStringLiteral("tileList"))->count(), 1);
    }

    void tilemapToolsFollowPanel()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QAction* tileBrush = findAction(&w, QStringLiteral("Pincel de peça"));
        QAction* terrainBrush = findAction(&w, QStringLiteral("Pincel de terreno"));
        QVERIFY(tileBrush && terrainBrush);
        QVERIFY(tileBrush->shortcut().isEmpty()); // sem atalho padrão
        QCOMPARE(tileBrush->toolTip(),
                 QStringLiteral("Pincel de peça — só em camada de tilemap; botão direito esvazia"));
        QVERIFY(!tileBrush->icon().isNull());
        QVERIFY(!terrainBrush->icon().isNull());
        tileBrush->trigger();
        QCOMPARE(w.canvas()->tool(), Tool::TileBrush);
        terrainBrush->trigger();
        QCOMPARE(w.canvas()->tool(), Tool::TerrainBrush);

        newTilemapLayer(w, QSize(8, 8));
        QCOMPARE(addTile(*w.document()), 0);
        QCOMPARE(addTile(*w.document()), 1);
        auto* tiles = w.findChild<QListWidget*>(QStringLiteral("tileList"));
        QCOMPARE(tiles->count(), 2);
        QCOMPARE(w.canvas()->currentTile(), 0); // o painel escolhe a primeira
        tiles->setCurrentRow(1);
        QCOMPARE(w.canvas()->currentTile(), 1);

        w.askTerrain = [](int) {
            return std::optional<std::pair<QString, QRgb>>({QStringLiteral("Grama"), qRgb(0, 200, 0)});
        };
        w.findChild<QAction*>(QStringLiteral("tilemap-new-terrain"))->trigger();
        QCOMPARE(w.canvas()->currentTerrain(), 0);
        auto* terrains = w.findChild<QListWidget*>(QStringLiteral("terrainList"));
        QCOMPARE(terrains->count(), 1);

        // Trocar de camada não perde a escolha (é do sprite, não da camada).
        w.layersPanel()->setCurrentLayer(0);
        QCOMPARE(w.canvas()->currentTile(), 1);
        emit w.canvas()->tilemapToolRefused();
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("O Pincel de peça e o Pincel de terreno só funcionam numa camada de tilemap."));
    }

    void newTerrainFromMenu()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        auto* newTerrain = w.findChild<QAction*>(QStringLiteral("tilemap-new-terrain"));
        QVERIFY(newTerrain);
        QVERIFY(!newTerrain->isEnabled()); // sem tamanho de peça ainda
        const int layer = newTilemapLayer(w, QSize(8, 8));
        QVERIFY(newTerrain->isEnabled());
        int number = 0;
        w.askTerrain = [&](int n) {
            number = n;
            return std::optional<std::pair<QString, QRgb>>({QStringLiteral("Grama"), qRgb(0, 200, 0)});
        };
        newTerrain->trigger();
        QCOMPARE(number, 1);
        const Sprite& s = w.document()->sprite();
        QCOMPARE(int(s.tileset().terrains.size()), 1);
        QCOMPARE(s.tileset().terrains[0].name, QStringLiteral("Grama"));
        QCOMPARE(int(s.tileset().tiles.size()), 15);
        QCOMPARE(s.layer(layer).tilemap->at(0, 0), s.tileset().terrains[0].tiles[kTerrainLayout[0]]);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Novo terreno"));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Terreno \"Grama\": molde 4×4 carimbado no mapa."));

        // Na camada comum não há onde carimbar: cria as peças e avisa.
        w.layersPanel()->setCurrentLayer(0);
        newTerrain->trigger();
        QCOMPARE(number, 2);
        QCOMPARE(int(s.tileset().terrains.size()), 2);
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("Terreno \"Grama\" criado sem o molde: precisa de um espaço 4×4 vazio numa camada de "
                                "tilemap."));
        w.askTerrain = [](int) { return std::optional<std::pair<QString, QRgb>>(); };
        newTerrain->trigger();
        QCOMPARE(int(s.tileset().terrains.size()), 2);

        w.document()->undoStack().undo();
        w.document()->undoStack().undo();
        w.document()->undoStack().undo(); // e a camada
        QVERIFY(!newTerrain->isEnabled());
    }

    void importTilesetAsksSize()
    {
        QTemporaryDir out;
        const QString path = out.filePath(QStringLiteral("peças.png"));
        QImage sheet(16, 8, QImage::Format_ARGB32);
        sheet.fill(Qt::transparent);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                sheet.setPixel(x, y, qRgb(200, 0, 0)); // a segunda peça é transparente e fica de fora
        QVERIFY(sheet.save(path));

        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.askTilesetImage = [&] { return path; };
        QSize locked(-5, -5);
        w.askTilemapLayer = [&](QSize l) {
            locked = l;
            return std::optional<QSize>(QSize(8, 8));
        };
        findAction(&w, QStringLiteral("Importar tileset…"))->trigger();
        QVERIFY(!locked.isValid());
        const Sprite& s = w.document()->sprite();
        QCOMPARE(s.tileset().tileSize, QSize(8, 8));
        QCOMPARE(int(s.tileset().tiles.size()), 1);
        QCOMPARE(s.layerCount(), 2); // sem tileset, cria também a camada de tilemap
        QVERIFY(s.layer(w.canvas()->currentLayer()).isTilemap());
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Tileset importado: 1 peça."));

        locked = QSize(-5, -5);
        findAction(&w, QStringLiteral("Importar tileset…"))->trigger();
        QCOMPARE(locked, QSize(-5, -5)); // já tem tamanho: não pergunta
        QCOMPARE(int(s.tileset().tiles.size()), 2);
        QCOMPARE(s.layerCount(), 2);

        w.askTilesetImage = [&] { return out.filePath(QStringLiteral("nada.png")); };
        findAction(&w, QStringLiteral("Importar tileset…"))->trigger();
        QCOMPARE(errors.size(), 1);
        QVERIFY2(errors.first().contains(QStringLiteral("nada.png")), qPrintable(errors.first()));
    }

    void tileFromSelectionCopiesPixels()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.document()->sprite().ensureCel(0, 0).setPixel(3, 2, qRgb(0, 0, 255));
        const int layer = newTilemapLayer(w, QSize(4, 4));
        QCOMPARE(layer, 1);
        w.layersPanel()->setCurrentLayer(0);
        w.document()->setSelection(QRect(2, 2, 8, 8));
        auto* button = w.findChild<QPushButton*>(QStringLiteral("tileFromSelection"));
        QVERIFY(button && button->isEnabled());
        button->click();
        const Sprite& s = w.document()->sprite();
        QCOMPARE(int(s.tileset().tiles.size()), 1);
        QCOMPARE(s.tileset().tiles[0].size(), QSize(4, 4));
        QCOMPARE(s.tileset().tiles[0].pixel(1, 0), qRgb(0, 0, 255));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Nova peça"));
    }

    void paintingEmptyCellWarns()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        newTilemapLayer(w, QSize(8, 8));
        emit w.document()->tilePixelsDiscarded();
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("Pinte sobre uma peça: células vazias do tilemap não guardam pixels."));
    }

    void exportGodotWritesFiles()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        const QString base = out.filePath(QStringLiteral("mapa.tscn"));
        const int layer = newTilemapLayer(w, QSize(8, 8));
        exportVia(w, ExportKind::GodotTilemap, base); // sem peças: recusa
        QCOMPARE(errors, QStringList{QStringLiteral("O sprite não tem camada de tilemap com peças.")});
        errors.clear();

        QImage tile(8, 8, QImage::Format_ARGB32);
        tile.fill(Qt::red);
        QCOMPARE(addTile(*w.document(), tile), 0);
        {
            TilemapStroke stroke(*w.document(), layer);
            stroke.stampTile(QPoint(0, 0), 0);
            QVERIFY(stroke.finish(QStringLiteral("Carimbar peça")));
        }
        ExportRequest initial;
        exportVia(w, ExportKind::GodotTilemap, base, &initial);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        for (const QString& p : godotExportPaths(base))
            QVERIFY2(QFile::exists(p), qPrintable(p));
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("Exportado para o Godot: mapa.tscn, mapa_tileset.tres e mapa_tileset.png"));

        exportVia(w, ExportKind::GodotTilemap, base, &initial);
        QCOMPARE(initial.kind, ExportKind::GodotTilemap); // reabre no último tipo, com a extensão dele
        QVERIFY2(initial.path.endsWith(QStringLiteral(".tscn")), qPrintable(initial.path));

        // Outro sprite sem tilemap: o pedido inicial volta para a spritesheet.
        w.setDocument(std::make_unique<Document>(Sprite::create(8, 8)));
        w.askExport = [&](const ExportRequest& in) {
            initial = in;
            return std::optional<ExportRequest>();
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        QCOMPARE(initial.kind, ExportKind::Spritesheet);
        QVERIFY2(initial.path.endsWith(QStringLiteral(".png")), qPrintable(initial.path));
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
        QCOMPARE(shortcuts("Varinha mágica"), KS{QKeySequence(Qt::Key_W)});
        QCOMPARE(shortcuts("Laço"), KS{QKeySequence(Qt::Key_Q)});
        QCOMPARE(shortcuts("Degradê"), KS{QKeySequence(Qt::SHIFT | Qt::Key_G)});
        QCOMPARE(shortcuts("Inverter seleção"), KS{QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I)});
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
        QCOMPARE(shortcuts("Exportar…"), KS{QKeySequence(Qt::CTRL | Qt::Key_E)});
    }

    void exportSpritesheetFromMenu()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        findAction(&w, QStringLiteral("Novo quadro"))->trigger();
        paint(*w.document(), {0, 0}, {3, 0});
        ExportRequest initial;
        exportVia(w, ExportKind::Spritesheet, out.filePath(QStringLiteral("s.png")), &initial);
        QCOMPARE(initial.path, QDir::home().filePath(QStringLiteral("Sem título.png")));
        QCOMPARE(initial.options, ExportOptions{});
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QCOMPARE(QImage(out.filePath(QStringLiteral("s.png"))).size(), QSize(64, 32));
        QVERIFY(QFile::exists(out.filePath(QStringLiteral("s.json"))));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Exportado: s.png"));

        // O próximo pedido parte do último: pasta, tipo e escala; o intervalo volta a ser todo.
        exportVia(w, ExportKind::Gif, out.filePath(QStringLiteral("x.gif")));
        w.askExport = [&](const ExportRequest& in) {
            initial = in;
            ExportRequest r = in;
            r.options.scale = 3;
            r.options.lastFrame = 0;
            return std::optional<ExportRequest>(r);
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        w.askExport = [&](const ExportRequest& in) {
            initial = in;
            return std::optional<ExportRequest>();
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        QCOMPARE(initial.kind, ExportKind::Gif);
        QCOMPARE(initial.path, out.filePath(QStringLiteral("Sem título.gif")));
        QCOMPARE(initial.options, (ExportOptions{3, true, 0, -1, {}}));
    }

    void exportGifFromMenu()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        findAction(&w, QStringLiteral("Novo quadro"))->trigger();
        paint(*w.document(), {0, 0}, {3, 0});
        exportVia(w, ExportKind::Gif, out.filePath(QStringLiteral("a.gif")));
        QVERIFY(errors.isEmpty());
        QImageReader reader(out.filePath(QStringLiteral("a.gif")));
        QCOMPARE(reader.imageCount(), 2);
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Exportado: a.gif"));
    }

    void exportPngSequenceFromMenu()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        findAction(&w, QStringLiteral("Novo quadro"))->trigger();
        exportVia(w, ExportKind::PngSequence, out.filePath(QStringLiteral("q.png")));
        QVERIFY(errors.isEmpty());
        QVERIFY(QFile::exists(out.filePath(QStringLiteral("q_000.png"))));
        QVERIFY(QFile::exists(out.filePath(QStringLiteral("q_001.png"))));
        QVERIFY(!QFile::exists(out.filePath(QStringLiteral("q_002.png"))));
    }

    void exportEachTagFromMenu()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        findAction(&w, QStringLiteral("Novo quadro"))->trigger();
        findAction(&w, QStringLiteral("Novo quadro"))->trigger();
        w.document()->sprite().tags() = {FrameTag{QStringLiteral("andar"), 0, 1},
                                         FrameTag{QStringLiteral("pular"), 2, 2}};
        const QString base = out.filePath(QStringLiteral("heroi.png"));
        w.askExport = [&](const ExportRequest& in) {
            ExportRequest r = in;
            r.kind = ExportKind::Spritesheet;
            r.path = base;
            r.tag = kExportEachTag;
            return std::optional<ExportRequest>(r);
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QCOMPARE(QImage(out.filePath(QStringLiteral("heroi_andar.png"))).size(), QSize(64, 32));
        QCOMPARE(QImage(out.filePath(QStringLiteral("heroi_pular.png"))).size(), QSize(32, 32));
        QVERIFY(!QFile::exists(base));
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("Exportado: 2 arquivos (heroi_andar.png … heroi_pular.png)"));

        // A tag fica no próximo pedido.
        ExportRequest initial;
        w.askExport = [&](const ExportRequest& in) {
            initial = in;
            ExportRequest r = in;
            r.path = base;
            r.tag = 1;
            return std::optional<ExportRequest>(r);
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        QCOMPARE(initial.tag, kExportEachTag);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QCOMPARE(QImage(base).size(), QSize(32, 32));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Exportado: heroi.png"));
    }

    void importReferenceImage()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        const QString file = out.filePath(QStringLiteral("foto.png"));
        QImage img(16, 16, QImage::Format_ARGB32);
        img.fill(qRgb(0, 180, 0));
        QVERIFY(img.save(file));
        QString title;
        w.askOpenPaths = [&](const QString& t, const QString&, bool) {
            title = t;
            return QStringList{file};
        };
        findAction(&w, QStringLiteral("Imagem de referência…"))->trigger();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QCOMPARE(title, QStringLiteral("Imagem de referência"));
        const Sprite& s = w.document()->sprite();
        QCOMPARE(s.layerCount(), 2);
        QVERIFY(s.layer(0).isReference());
        QCOMPARE(s.layer(0).name, QStringLiteral("foto"));
        QCOMPARE(w.layersPanel()->currentLayer(), 1);
        QCOMPARE(w.canvas()->currentLayer(), 1);
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Referência adicionada: foto"));

        exportVia(w, ExportKind::Spritesheet, out.filePath(QStringLiteral("s.png")));
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        const QImage exported(out.filePath(QStringLiteral("s.png")));
        QCOMPARE(qAlpha(exported.pixel(5, 5)), 0);

        w.document()->undoStack().undo();
        QCOMPARE(s.layerCount(), 1);
        QCOMPARE(w.canvas()->currentLayer(), 0);

        // Arquivo que não é imagem: mensagem de erro, nada muda.
        const QString bad = out.filePath(QStringLiteral("ruim.png"));
        QFile f(bad);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("nada");
        f.close();
        w.askOpenPaths = [&](const QString&, const QString&, bool) { return QStringList{bad}; };
        findAction(&w, QStringLiteral("Imagem de referência…"))->trigger();
        QCOMPARE(errors.size(), 1);
        QVERIFY(errors.first().contains(QStringLiteral("ruim.png")));
        QCOMPARE(s.layerCount(), 1);
    }

    void colorButtonsShowTheirColor()
    {
        // O tema põe uma textura (border-image) em todo QPushButton; os botões de cor dos diálogos têm de
        // mostrar a cor escolhida mesmo assim.
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QRgb R = qRgb(0xC0, 0x3A, 0x3A);
        const QRgb G = qRgb(0x3A, 0x8C, 0x4E);
        auto center = [](QWidget& dialog, QPushButton* b) {
            dialog.show();
            QCoreApplication::processEvents();
            const QImage img = b->grab().toImage();
            return img.pixel(img.width() / 2, img.height() / 2) | 0xff000000;
        };
        {
            RampOptions o;
            o.base = R;
            RampDialog d(o, &w);
            QCOMPARE(center(d, d.findChild<QPushButton*>(QStringLiteral("rampBase"))), R);
        }
        {
            ReplaceColorDialog d(R, G, &w);
            QCOMPARE(center(d, d.findChild<QPushButton*>(QStringLiteral("replaceFrom"))), R);
            QCOMPARE(center(d, d.findChild<QPushButton*>(QStringLiteral("replaceTo"))), G);
        }
        {
            OutlineDialog d(G, &w);
            QCOMPARE(center(d, d.findChild<QPushButton*>(QStringLiteral("outlineColor"))), G);
        }
        {
            FrameTag t;
            t.color = G;
            TagDialog d(t, false, &w);
            QCOMPARE(center(d, d.findChild<QPushButton*>(QStringLiteral("tagColor"))), G);
        }
        {
            NewSpriteDialog d(&w);
            QCOMPARE(center(d, d.findChild<QPushButton*>(QStringLiteral("backgroundColor"))), qRgb(0, 0, 0));
        }
    }

    void animateTileFromPanel()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        newTilemapLayer(w, QSize(8, 8));
        QImage tile(8, 8, QImage::Format_ARGB32);
        tile.fill(Qt::red);
        QCOMPARE(addTile(*w.document(), tile), 0);
        auto* animate = w.tilesetPanel()->findChild<QPushButton*>(QStringLiteral("tileAnimate"));
        QVERIFY(animate && animate->isEnabled());
        animate->click(); // cancelou
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Nova peça"));
        int current = 0;
        QString title;
        w.askTileFrames = [&](int c, const QString& t) {
            current = c;
            title = t;
            return std::optional<int>(4);
        };
        animate->click();
        QCOMPARE(current, 1);
        QCOMPARE(title, QStringLiteral("Animar peça"));
        Sprite& s = w.document()->sprite();
        QCOMPARE(tileFrameCount(s.tileset(), 0), 4);
        QCOMPARE(s.frameCount(), 4);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Animar peça"));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Peça animada com 4 quadros."));
        animate->click();
        QCOMPARE(current, 4); // reabre com a contagem atual

        // O painel mostra o quadro da peça do quadro atual da linha do tempo.
        s.tileset().extraFrames[0][0].fill(Qt::blue);
        w.timelinePanel()->setCurrentFrame(1);
        auto* list = w.tilesetPanel()->findChild<QListWidget*>(QStringLiteral("tileList"));
        const QImage icon = list->item(0)->icon().pixmap(list->iconSize()).toImage();
        QCOMPARE(icon.pixel(icon.width() / 2, icon.height() / 2), qRgb(0, 0, 255));
    }

    void animateTerrainFromPanel()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        newTilemapLayer(w, QSize(8, 8));
        w.askTerrain = [](int) {
            return std::optional<std::pair<QString, QRgb>>({QStringLiteral("Grama"), qRgb(0, 200, 0)});
        };
        w.findChild<QAction*>(QStringLiteral("tilemap-new-terrain"))->trigger();
        QString title;
        w.askTileFrames = [&](int, const QString& t) {
            title = t;
            return std::optional<int>(3);
        };
        auto* animate = w.tilesetPanel()->findChild<QPushButton*>(QStringLiteral("terrainAnimate"));
        QVERIFY(animate && animate->isEnabled());
        animate->click();
        QCOMPARE(title, QStringLiteral("Animar terreno"));
        const Sprite& s = w.document()->sprite();
        for (int mask = 1; mask < 16; ++mask)
            QCOMPARE(tileFrameCount(s.tileset(), s.tileset().terrains[0].tiles[size_t(mask)]), 3);
        QCOMPARE(s.frameCount(), 3);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Animar terreno"));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Terreno \"Grama\" animado com 3 quadros."));
    }

    void undoAnimateOnLastFrame()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        newTilemapLayer(w, QSize(8, 8));
        QCOMPARE(addTile(*w.document(), QImage()), 0);
        w.askTileFrames = [](int, const QString&) { return std::optional<int>(4); };
        w.tilesetPanel()->findChild<QPushButton*>(QStringLiteral("tileAnimate"))->click();
        QCOMPARE(w.document()->sprite().frameCount(), 4);
        w.timelinePanel()->setCurrentFrame(3);
        QCOMPARE(w.canvas()->currentFrame(), 3);
        w.document()->undoStack().undo();
        QCOMPARE(w.document()->sprite().frameCount(), 1);
        QCOMPARE(w.canvas()->currentFrame(), 0);
        QCOMPARE(w.timelinePanel()->currentFrame(), 0);
        w.document()->undoStack().redo();
        QCOMPARE(w.document()->sprite().frameCount(), 4);
    }

    void exportErrorShowsMessage()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        Document* before = w.document();
        exportVia(w, ExportKind::Spritesheet, out.filePath(QStringLiteral("nao/existe/x.png")));
        QCOMPARE(errors.size(), 1);
        QVERIFY(errors.first().contains(QStringLiteral("x.png")));
        QCOMPARE(w.document(), before);
        QVERIFY(QDir(out.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty());
    }

    void exportCancelDoesNothing()
    {
        QTemporaryDir out;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        int calls = 0;
        w.askExport = [&](const ExportRequest&) {
            ++calls;
            return std::optional<ExportRequest>();
        };
        findAction(&w, QStringLiteral("Exportar…"))->trigger();
        QCOMPARE(calls, 1);
        QVERIFY(errors.isEmpty());
        QVERIFY(w.statusBar()->currentMessage().isEmpty());
    }

    void exportCommitsFloating()
    {
        QTemporaryDir out;
        MainWindow w;
        QVERIFY(showActive(w));
        hook(w, QMessageBox::Discard);
        floatPixelTo44(w);
        QVERIFY(w.canvas()->hasFloating());
        exportVia(w, ExportKind::PngSequence, out.filePath(QStringLiteral("f.png")));
        QVERIFY(!w.canvas()->hasFloating());
        QCOMPARE(QImage(out.filePath(QStringLiteral("f_000.png"))).pixel(4, 4), qRgba(255, 0, 0, 255));
    }

    void importPngCreatesDocument()
    {
        QTemporaryDir in;
        const QString png = writePng(in.filePath(QStringLiteral("i.png")), {5, 3}, qRgb(10, 20, 30));
        MainWindow w;
        hook(w, QMessageBox::Discard);
        bool multiple = true;
        w.askOpenPaths = [&](const QString&, const QString&, bool many) {
            multiple = many;
            return QStringList{png};
        };
        findAction(&w, QStringLiteral("PNG…"))->trigger();
        QVERIFY(errors.isEmpty());
        QVERIFY(!multiple);
        QCOMPARE(w.document()->sprite().size(), QSize(5, 3));
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(2, 1), qRgb(10, 20, 30));
        QVERIFY(w.document()->isModified());
        QVERIFY(w.document()->filePath().isEmpty());
        QCOMPARE(w.windowTitle(), QStringLiteral("Sem título[*] — ArtLab"));
        QVERIFY(w.isWindowModified());
        QCOMPARE(w.canvas()->document(), w.document());
    }

    void importOverDiscardedChangesStaysModified()
    {
        // O documento que sai (descartado) não pode mexer no título do novo ao ser destruído.
        QTemporaryDir in;
        const QString png = writePng(in.filePath(QStringLiteral("i.png")), {5, 3}, qRgb(10, 20, 30));
        MainWindow w;
        hook(w, QMessageBox::Discard);
        paint(*w.document(), {1, 1}, {1, 1});
        w.askOpenPaths = [&](const QString&, const QString&, bool) { return QStringList{png}; };
        findAction(&w, QStringLiteral("PNG…"))->trigger();
        QCOMPARE(asked, 1);
        QCOMPARE(w.document()->sprite().size(), QSize(5, 3));
        QVERIFY(w.document()->isModified());
        QVERIFY(w.isWindowModified());
    }

    void importSequenceFromMenu()
    {
        QTemporaryDir in;
        const QStringList files{writePng(in.filePath(QStringLiteral("f10.png")), {4, 4}, qRgb(0, 0, 3)),
                                writePng(in.filePath(QStringLiteral("f2.png")), {4, 4}, qRgb(0, 0, 2)),
                                writePng(in.filePath(QStringLiteral("f1.png")), {4, 4}, qRgb(0, 0, 1))};
        MainWindow w;
        hook(w, QMessageBox::Discard);
        bool multiple = false;
        w.askOpenPaths = [&](const QString&, const QString&, bool many) {
            multiple = many;
            return files;
        };
        findAction(&w, QStringLiteral("Sequência de PNGs…"))->trigger();
        QVERIFY(errors.isEmpty());
        QVERIFY(multiple);
        const Sprite& sprite = w.document()->sprite();
        QCOMPARE(sprite.frameCount(), 3);
        for (int f = 0; f < 3; ++f)
            QCOMPARE(sprite.cel(0, f).pixel(0, 0), qRgb(0, 0, f + 1));
        QCOMPARE(w.previewPanel()->document(), w.document());
    }

    void importSpritesheetUsesSlice()
    {
        QTemporaryDir in;
        QImage sheet(32, 16, QImage::Format_ARGB32);
        sheet.fill(qRgb(255, 0, 0));
        for (int y = 0; y < 16; ++y)
            for (int x = 16; x < 32; ++x)
                sheet.setPixel(x, y, qRgb(0, 0, 255));
        const QString path = in.filePath(QStringLiteral("sheet.png"));
        QVERIFY(sheet.save(path));
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.askOpenPaths = [&](const QString&, const QString&, bool) { return QStringList{path}; };
        QSize seen;
        w.askSlice = [&](const QImage& image) {
            seen = image.size();
            return std::optional<SliceOptions>(SliceOptions{16, 16, 0, 0, true});
        };
        findAction(&w, QStringLiteral("Spritesheet…"))->trigger();
        QVERIFY(errors.isEmpty());
        QCOMPARE(seen, QSize(32, 16));
        QCOMPARE(w.document()->sprite().size(), QSize(16, 16));
        QCOMPARE(w.document()->sprite().frameCount(), 2);
        QCOMPARE(w.document()->sprite().cel(0, 1).pixel(0, 0), qRgb(0, 0, 255));
    }

    void importSpritesheetCancelAtSlice()
    {
        QTemporaryDir in;
        const QString path = writePng(in.filePath(QStringLiteral("sheet.png")), {32, 16}, qRgb(1, 2, 3));
        MainWindow w;
        hook(w, QMessageBox::Discard);
        Document* before = w.document();
        w.askOpenPaths = [&](const QString&, const QString&, bool) { return QStringList{path}; };
        findAction(&w, QStringLiteral("Spritesheet…"))->trigger();
        QCOMPARE(w.document(), before);
        QVERIFY(errors.isEmpty());
    }

    void importErrorKeepsDocument()
    {
        QTemporaryDir in;
        const QStringList files{writePng(in.filePath(QStringLiteral("a.png")), {4, 4}, qRgb(1, 1, 1)),
                                writePng(in.filePath(QStringLiteral("b.png")), {5, 5}, qRgb(1, 1, 1))};
        MainWindow w;
        hook(w, QMessageBox::Discard);
        paint(*w.document(), {1, 1}, {1, 1});
        Document* before = w.document();
        w.askOpenPaths = [&](const QString&, const QString&, bool) { return files; };
        findAction(&w, QStringLiteral("Sequência de PNGs…"))->trigger();
        QCOMPARE(errors.size(), 1);
        QCOMPARE(w.document(), before);
        QCOMPARE(asked, 0); // o erro aparece antes de perguntar sobre as alterações
    }

    void importAsksToSaveChanges()
    {
        QTemporaryDir in;
        const QString png = writePng(in.filePath(QStringLiteral("i.png")), {5, 3}, qRgb(10, 20, 30));
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        paint(*w.document(), {1, 1}, {1, 1});
        Document* before = w.document();
        w.askOpenPaths = [&](const QString&, const QString&, bool) { return QStringList{png}; };
        findAction(&w, QStringLiteral("PNG…"))->trigger();
        QCOMPARE(asked, 1);
        QCOMPARE(w.document(), before);
        QCOMPARE(w.document()->sprite().size(), QSize(32, 32));
    }

    void paletteImportExport()
    {
        QTemporaryDir in;
        const QString hex = in.filePath(QStringLiteral("p.hex"));
        {
            QFile f(hex);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("ff0000\n00ff00\n");
        }
        MainWindow w;
        hook(w, QMessageBox::Discard);
        const QList<QRgb> original = w.document()->sprite().palette().colors();
        QString filter;
        w.askOpenPaths = [&](const QString&, const QString& f, bool) {
            filter = f;
            return QStringList{hex};
        };
        findAction(&w, QStringLiteral("Importar paleta…"))->trigger();
        QVERIFY(errors.isEmpty());
        QVERIFY(filter.contains(QStringLiteral("*.gpl")) && filter.contains(QStringLiteral("*.hex")));
        QCOMPARE(w.document()->sprite().palette().colors(), (QList<QRgb>{qRgb(255, 0, 0), qRgb(0, 255, 0)}));
        QCOMPARE(w.document()->undoStack().count(), 1);
        w.document()->undoStack().undo();
        QCOMPARE(w.document()->sprite().palette().colors(), original);

        QString suggested;
        w.askSaveFile = [&](const QString&, const QString& s, const QString&) {
            suggested = s;
            return in.filePath(QStringLiteral("saida"));
        };
        findAction(&w, QStringLiteral("Exportar paleta…"))->trigger();
        QVERIFY(errors.isEmpty());
        QVERIFY(suggested.endsWith(QStringLiteral(".gpl")));
        QString error;
        QCOMPARE(loadPaletteFile(in.filePath(QStringLiteral("saida.gpl")), &error), original);
    }

    void paletteImportErrorShowsMessage()
    {
        QTemporaryDir in;
        const QString bad = in.filePath(QStringLiteral("p.hex"));
        {
            QFile f(bad);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("isto nao e cor\n");
        }
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.askOpenPaths = [&](const QString&, const QString&, bool) { return QStringList{bad}; };
        findAction(&w, QStringLiteral("Importar paleta…"))->trigger();
        QCOMPARE(errors.size(), 1);
        QCOMPARE(w.document()->undoStack().count(), 0);
    }

    void openLargeProjectAsks()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("grande.pxa"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(hugeProjectZip());
        }
        MainWindow w;
        hook(w, QMessageBox::Discard);
        Document* before = w.document();
        QStringList askedFor;
        bool answer = false;
        w.askOpenLarge = [&](const QString& name) {
            askedFor << name;
            return answer;
        };
        QVERIFY(!w.openFile(path));
        QCOMPARE(askedFor, QStringList{QStringLiteral("grande.pxa")});
        QVERIFY(errors.isEmpty()); // recusou: sem mensagem de erro
        QCOMPARE(w.document(), before);

        // Aceitando, abre sem o limite (aqui os PNGs não existem: erro de arquivo corrompido).
        answer = true;
        QVERIFY(!w.openFile(path));
        QCOMPARE(askedFor.size(), 2);
        QCOMPARE(errors.size(), 1);
        QVERIFY(!errors.first().contains(QStringLiteral("grande demais")));
        QCOMPARE(w.document(), before);
    }

    void recentFilesTrackOpenAndSave()
    {
        QTemporaryDir dir;
        const QString a = dir.filePath(QStringLiteral("a.pxa"));
        const QString b = dir.filePath(QStringLiteral("b.pxa"));
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QVERIFY(w.saveTo(a));
        QVERIFY(w.saveTo(b));
        QCOMPARE(w.recentFiles(), (QStringList{b, a}));
        QAction* first = findAction(&w, QStringLiteral("&1 b.pxa"));
        QAction* second = findAction(&w, QStringLiteral("&2 a.pxa"));
        QVERIFY(first && second);
        QCOMPARE(second->toolTip(), QDir::toNativeSeparators(a));
        QVERIFY(!findAction(&w, QStringLiteral("Nenhum arquivo recente")));
        QVERIFY(findAction(&w, QStringLiteral("Limpar lista"))->isEnabled());
        second->trigger();
        QCOMPARE(w.document()->filePath(), a);
        QCOMPARE(w.recentFiles(), (QStringList{a, b}));

        // Sem repetição e no máximo 10; a lista vale para as outras janelas.
        for (int i = 0; i < 12; ++i)
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("n%1.pxa").arg(i))));
        QCOMPARE(w.recentFiles().size(), 10);
        QCOMPARE(w.recentFiles().first(), dir.filePath(QStringLiteral("n11.pxa")));
        MainWindow other;
        QCOMPARE(other.recentFiles(), w.recentFiles());
    }

    void recentMissingFileIsRemoved()
    {
        QTemporaryDir dir;
        const QString a = dir.filePath(QStringLiteral("a.pxa"));
        const QString b = dir.filePath(QStringLiteral("b.pxa"));
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QVERIFY(w.saveTo(a));
        QVERIFY(w.saveTo(b));
        QVERIFY(QFile::remove(a));
        findAction(&w, QStringLiteral("&2 a.pxa"))->trigger();
        QCOMPARE(errors, QStringList{QStringLiteral("O arquivo \"a.pxa\" não existe mais.")});
        QCOMPARE(w.recentFiles(), QStringList{b});
        QCOMPARE(w.document()->filePath(), b);
    }

    void clearRecentList()
    {
        QTemporaryDir dir;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.pxa"))));
        findAction(&w, QStringLiteral("Limpar lista"))->trigger();
        QVERIFY(w.recentFiles().isEmpty());
        QAction* none = findAction(&w, QStringLiteral("Nenhum arquivo recente"));
        QVERIFY(none);
        QVERIFY(!none->isEnabled());
        QVERIFY(!findAction(&w, QStringLiteral("Limpar lista"))->isEnabled());
    }

    void autosaveOnlyWhenChanged()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        auto* timer = w.findChild<QTimer*>(QStringLiteral("autosaveTimer"));
        QVERIFY(timer);
        QCOMPARE(timer->interval(), 120000);
        QVERIFY(timer->isActive());

        w.autosaveNow();
        QVERIFY(recoveryFiles().isEmpty());
        paint(*w.document(), {1, 1}, {2, 2});
        w.autosaveNow();
        const QStringList files = recoveryFiles();
        QCOMPARE(files.size(), 2);
        QString pxa;
        for (const QString& f : files)
            if (f.endsWith(QStringLiteral(".pxa")))
                pxa = recoveryPath(f);
        QString error;
        auto copy = loadPxa(pxa, &error);
        QVERIFY2(copy, qPrintable(error));
        QCOMPARE(copy->cel(0, 0).pixel(1, 1), qRgba(255, 0, 0, 255));

        // Sem mudança desde a última cópia: não grava de novo.
        QVERIFY(QFile::remove(pxa));
        w.autosaveNow();
        QVERIFY(!QFile::exists(pxa));
        // Desfazer também é mudança.
        w.document()->undoStack().undo();
        w.document()->undoStack().redo();
        w.autosaveNow();
        QVERIFY(QFile::exists(pxa));
    }

    void saveClearsRecovery()
    {
        QTemporaryDir dir;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        paint(*w.document(), {1, 1}, {2, 2});
        w.autosaveNow();
        QCOMPARE(recoveryFiles().size(), 2);
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("x.pxa"))));
        QVERIFY(recoveryFiles().isEmpty());
        // Desfazer até o estado salvo também apaga a cópia.
        paint(*w.document(), {3, 3}, {3, 3});
        w.autosaveNow();
        QCOMPARE(recoveryFiles().size(), 2);
        w.document()->undoStack().undo();
        QVERIFY(recoveryFiles().isEmpty());
    }

    void closeClearsRecovery()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        paint(*w.document(), {1, 1}, {2, 2});
        w.autosaveNow();
        QCOMPARE(recoveryFiles().size(), 2);
        QVERIFY(w.close());
        QVERIFY(recoveryFiles().isEmpty());
    }

    void closeCancelledKeepsRecovery()
    {
        MainWindow w;
        hook(w, QMessageBox::Cancel);
        paint(*w.document(), {1, 1}, {2, 2});
        w.autosaveNow();
        QVERIFY(!w.close());
        QCOMPARE(recoveryFiles().size(), 2);
    }

    void offerRecoveryRestores()
    {
        QTemporaryDir dir;
        writeOrphan(QStringLiteral("orfao"), pxaBytes(dir.path(), qRgb(0, 0, 255)), QStringLiteral("x/y.pxa"),
                    QDateTime::currentDateTimeUtc());
        MainWindow w;
        hook(w, QMessageBox::Discard);
        RecoveryEntry seen;
        w.askRestore = [&](const RecoveryEntry& e) {
            seen = e;
            return QMessageBox::Yes;
        };
        w.offerRecovery();
        QCOMPARE(seen.id, QStringLiteral("orfao"));
        QCOMPARE(seen.name, QStringLiteral("y.pxa"));
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(1, 1), qRgb(0, 0, 255));
        QCOMPARE(w.document()->filePath(), QStringLiteral("x/y.pxa"));
        QVERIFY(w.document()->isModified());
        QCOMPARE(w.windowTitle(), QStringLiteral("y.pxa[*] — ArtLab"));
        QVERIFY(!QFile::exists(recoveryPath(QStringLiteral("orfao.pxa"))));
        QVERIFY(!QFile::exists(recoveryPath(QStringLiteral("orfao.json"))));
    }

    void offerRecoveryDiscardAndLater()
    {
        QTemporaryDir dir;
        writeOrphan(QStringLiteral("um"), pxaBytes(dir.path(), qRgb(0, 0, 255)), QStringLiteral("x/um.pxa"),
                    QDateTime::currentDateTimeUtc());
        MainWindow w;
        hook(w, QMessageBox::Discard);
        Document* before = w.document();
        int calls = 0;
        w.askRestore = [&](const RecoveryEntry&) {
            ++calls;
            return QMessageBox::Discard;
        };
        w.offerRecovery();
        QCOMPARE(calls, 1);
        QVERIFY(recoveryFiles().isEmpty());
        QCOMPARE(w.document(), before);

        writeOrphan(QStringLiteral("dois"), pxaBytes(dir.path(), qRgb(0, 0, 255)), QStringLiteral("x/dois.pxa"),
                    QDateTime::currentDateTimeUtc());
        w.askRestore = [&](const RecoveryEntry&) {
            ++calls;
            return QMessageBox::Cancel;
        };
        w.offerRecovery();
        QCOMPARE(calls, 2);
        QCOMPARE(recoveryFiles().size(), 2);
        QCOMPARE(w.document(), before);
    }

    void offerRecoveryNothingToOffer()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        int calls = 0;
        w.askRestore = [&](const RecoveryEntry&) {
            ++calls;
            return QMessageBox::Yes;
        };
        w.offerRecovery();
        QCOMPARE(calls, 0);
    }

    void offerRecoveryCorruptFile()
    {
        writeOrphan(QStringLiteral("ruim"), QByteArray("lixo lixo lixo"), QStringLiteral("x/ruim.pxa"),
                    QDateTime::currentDateTimeUtc());
        MainWindow w;
        hook(w, QMessageBox::Discard);
        Document* before = w.document();
        w.askRestore = [](const RecoveryEntry&) { return QMessageBox::Yes; };
        w.offerRecovery();
        QCOMPARE(errors.size(), 1);
        QVERIFY(errors.first().contains(QStringLiteral("ruim.pxa")));
        QCOMPARE(w.document(), before);
        QVERIFY(recoveryFiles().isEmpty());
    }

    void otherWindowIsNotOffered()
    {
        MainWindow first;
        MainWindow second;
        hook(first, QMessageBox::Discard);
        hook(second, QMessageBox::Discard);
        paint(*first.document(), {1, 1}, {2, 2});
        first.autosaveNow();
        QCOMPARE(recoveryFiles().size(), 2);
        int calls = 0;
        second.askRestore = [&](const RecoveryEntry&) {
            ++calls;
            return QMessageBox::Yes;
        };
        second.offerRecovery();
        QCOMPARE(calls, 0);
        QCOMPARE(recoveryFiles().size(), 2);
    }

    void selectionToolsFollowSelectInToolbar()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        auto* tools = w.findChild<QToolBar*>(QStringLiteral("toolsToolBar"));
        QStringList names;
        for (QAction* a : tools->actions())
            if (!a->isSeparator() && !a->text().isEmpty())
                names << a->text();
        const qsizetype at = names.indexOf(QStringLiteral("Seleção"));
        QVERIFY(at >= 0);
        QCOMPARE(names.mid(at, 4), (QStringList{"Seleção", "Varinha mágica", "Laço", "Mover"}));
        QCOMPARE(findAction(&w, QStringLiteral("Seleção"))->toolTip(),
                 QStringLiteral("Seleção retangular (M) — Shift soma, Alt tira"));
        QTest::keyClick(&w, Qt::Key_W);
        QCOMPARE(w.canvas()->tool(), Tool::MagicWand);
        QTest::keyClick(&w, Qt::Key_Q);
        QCOMPARE(w.canvas()->tool(), Tool::Lasso);
        QVERIFY(findAction(&w, QStringLiteral("Laço"))->isChecked());
        const qsizetype bucket = names.indexOf(QStringLiteral("Balde"));
        QCOMPARE(names.value(bucket + 1), QStringLiteral("Degradê"));
        QTest::keyClick(&w, Qt::Key_G, Qt::ShiftModifier);
        QCOMPARE(w.canvas()->tool(), Tool::Gradient);
    }

    void invertSelection()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QAction* invert = w.findChild<QAction*>(QStringLiteral("invert-selection"));
        QVERIFY(invert);
        const QSize size = w.document()->sprite().size();
        w.document()->setSelection(QRect(0, 0, 4, 4));
        invert->trigger();
        QVERIFY(!w.document()->selection().contains(QPoint(0, 0)));
        QVERIFY(w.document()->selection().contains(QPoint(10, 10)));
        w.document()->setSelection(QRegion());
        invert->trigger();
        QCOMPARE(w.document()->selection(), QRegion(QRect(QPoint(0, 0), size)));
        invert->trigger();
        QVERIFY(w.document()->selection().isEmpty());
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
            {"paletteDock", "Paleta"}, {"layersDock", "Camadas"}, {"toolOptionsDock", "Pincel"},
            {"tilesetDock", "Tileset"}};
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
        QCOMPARE(w.document()->selection(), QRegion(0, 0, 32, 32));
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

    void sizeActionsInImageMenu()
    {
        MainWindow w;
        auto* canvasSize = w.findChild<QAction*>(QStringLiteral("canvas-size"));
        auto* spriteSize = w.findChild<QAction*>(QStringLiteral("sprite-size"));
        QVERIFY(canvasSize && spriteSize);
        QCOMPARE(canvasSize->text(), QStringLiteral("Tamanho da tela…"));
        QCOMPARE(spriteSize->text(), QStringLiteral("Redimensionar sprite…"));
        QMenu* image = nullptr;
        for (QAction* a : w.menuBar()->actions())
            if (a->text() == QStringLiteral("Imagem"))
                image = a->menu();
        QVERIFY(image);
        QVERIFY(image->actions().contains(canvasSize));
        QVERIFY(image->actions().contains(spriteSize));
    }

    void canvasSizeActionResizes()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QSize asked;
        w.askCanvasSize = [&](QSize current) {
            asked = current;
            return std::optional<std::pair<QSize, CanvasAnchor>>({QSize(48, 40), CanvasAnchor{0, 0}});
        };
        w.findChild<QAction*>(QStringLiteral("canvas-size"))->trigger();
        QCOMPARE(asked, QSize(32, 32));
        QCOMPARE(w.document()->sprite().size(), QSize(48, 40));
        auto* size = w.findChild<QLabel*>(QStringLiteral("sizeLabel"));
        QCOMPARE(size->text(), QStringLiteral("48×40 px"));
        w.document()->undoStack().undo();
        QCOMPARE(w.document()->sprite().size(), QSize(32, 32));
        QCOMPARE(size->text(), QStringLiteral("32×32 px"));
        QVERIFY(errors.isEmpty());
    }

    void spriteSizeActionScales()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.askSpriteSize = [](QSize) { return std::optional<QSize>(QSize(64, 64)); };
        w.findChild<QAction*>(QStringLiteral("sprite-size"))->trigger();
        QCOMPARE(w.document()->sprite().size(), QSize(64, 64));
        QCOMPARE(w.document()->undoStack().count(), 1);
        w.askSpriteSize = [](QSize) { return std::optional<QSize>(); };
        w.findChild<QAction*>(QStringLiteral("sprite-size"))->trigger();
        QCOMPARE(w.document()->undoStack().count(), 1);
        QVERIFY(errors.isEmpty());
    }

    void canvasSizeErrorShown()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        Sprite& s = w.document()->sprite();
        for (int f = 1; f < 65; ++f)
            s.addFrame();
        for (int f = 0; f < 65; ++f)
            s.ensureCel(0, f);
        w.askCanvasSize = [](QSize) {
            return std::optional<std::pair<QSize, CanvasAnchor>>({QSize(2048, 2048), CanvasAnchor{}});
        };
        w.findChild<QAction*>(QStringLiteral("canvas-size"))->trigger();
        QCOMPARE(errors.size(), 1);
        QCOMPARE(s.size(), QSize(32, 32));
    }

    void newTagFromSelection()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        for (int i = 0; i < 4; ++i)
            addFrame(*w.document(), 0, false);
        QCOMPARE(w.document()->sprite().frameCount(), 5);
        QVERIFY(showActive(w));
        TimelinePanel* t = w.timelinePanel();
        t->setCurrentFrame(1);
        auto* grid = t->findChild<QWidget*>(QStringLiteral("timelineGrid"));
        QTest::mouseClick(grid, Qt::LeftButton, Qt::ShiftModifier, t->headerRect(3).center());
        QCOMPARE(t->selectedFrames(), QList<int>({1, 2, 3}));
        FrameTag asked;
        bool askedEditing = true;
        w.askTag = [&](const FrameTag& initial, bool editing) {
            asked = initial;
            askedEditing = editing;
            TagDialogResult r;
            r.tag = initial;
            r.tag.name = QStringLiteral("walk");
            return std::optional<TagDialogResult>(r);
        };
        w.findChild<QAction*>(QStringLiteral("new-tag"))->trigger();
        QCOMPARE(askedEditing, false);
        QCOMPARE(asked.from, 1);
        QCOMPARE(asked.to, 3);
        QCOMPARE(asked.color, defaultTagColor(0));
        const auto& tags = w.document()->sprite().tags();
        QCOMPARE(int(tags.size()), 1);
        QCOMPARE(tags[0].name, QStringLiteral("walk"));
        QCOMPARE(tags[0].from, 1);
        QCOMPARE(tags[0].to, 3);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Nova tag"));
        QVERIFY(errors.isEmpty());

        // Cancelar não muda nada.
        w.askTag = [](const FrameTag&, bool) { return std::optional<TagDialogResult>(); };
        const int steps = w.document()->undoStack().count();
        w.findChild<QAction*>(QStringLiteral("new-tag"))->trigger();
        QCOMPARE(w.document()->undoStack().count(), steps);
    }

    void tagClickEditsAndRemoves()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        for (int i = 0; i < 4; ++i)
            addFrame(*w.document(), 0, false);
        FrameTag a;
        a.name = QStringLiteral("walk");
        a.from = 0;
        a.to = 1;
        QCOMPARE(addTag(*w.document(), a), 0);
        FrameTag b;
        b.name = QStringLiteral("idle");
        b.from = 3;
        b.to = 4;
        QCOMPARE(addTag(*w.document(), b), 1);

        bool askedEditing = false;
        FrameTag asked;
        w.askTag = [&](const FrameTag& initial, bool editing) {
            asked = initial;
            askedEditing = editing;
            TagDialogResult r;
            r.tag = initial;
            r.tag.name = QStringLiteral("run");
            return std::optional<TagDialogResult>(r);
        };
        emit w.timelinePanel()->tagClicked(0);
        QVERIFY(askedEditing);
        QCOMPARE(asked.name, QStringLiteral("walk"));
        QCOMPARE(w.document()->sprite().tags()[0].name, QStringLiteral("run"));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Editar tag"));

        // Nova tag sobre quadros que já têm tag: erro na janela, nada muda.
        w.timelinePanel()->setCurrentFrame(4);
        w.findChild<QAction*>(QStringLiteral("new-tag"))->trigger();
        QCOMPARE(errors.size(), 1);
        QCOMPARE(int(w.document()->sprite().tags().size()), 2);

        w.askTag = [](const FrameTag& initial, bool) {
            TagDialogResult r;
            r.tag = initial;
            r.remove = true;
            return std::optional<TagDialogResult>(r);
        };
        emit w.timelinePanel()->tagClicked(0);
        QCOMPARE(int(w.document()->sprite().tags().size()), 1);
        QCOMPARE(w.document()->sprite().tags()[0].name, QStringLiteral("idle"));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Apagar tag"));
    }

    void tileModeActionTogglesCanvas()
    {
        MainWindow w;
        auto* a = w.findChild<QAction*>(QStringLiteral("tile-mode"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Modo ladrilho"));
        QVERIFY(a->isCheckable());
        QVERIFY(!a->isChecked());
        QVERIFY(!w.canvas()->isTiled());
        bool inView = false;
        for (QAction* m : w.menuBar()->actions())
            if (m->text() == QStringLiteral("Ver") && m->menu()->actions().contains(a))
                inView = true;
        QVERIFY(inView);
        a->trigger();
        QVERIFY(w.canvas()->isTiled());
        a->trigger();
        QVERIFY(!w.canvas()->isTiled());
    }

    void outlineActionAppliesToCel()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        auto* a = w.findChild<QAction*>(QStringLiteral("outline"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Contorno…"));
        QCOMPARE(a->shortcut(), QKeySequence(Qt::SHIFT | Qt::Key_O));
        bool inImage = false;
        for (QAction* m : w.menuBar()->actions())
            if (m->text() == QStringLiteral("Imagem") && m->menu()->actions().contains(a))
                inImage = true;
        QVERIFY(inImage);
        w.document()->sprite().ensureCel(0, 0).setPixel(5, 5, qRgba(255, 0, 0, 255));
        const QRgb K = qRgba(0, 0, 255, 255);
        QRgb asked = 0;
        w.askOutline = [&](QRgb color) {
            asked = color;
            OutlineOptions o;
            o.color = K;
            return std::optional<OutlineOptions>(o);
        };
        a->trigger();
        QCOMPARE(asked, w.findChild<ColorSwatches*>()->primary());
        QCOMPARE(w.document()->sprite().cel(0, 0).pixel(4, 5), K);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Contorno"));
        const int steps = w.document()->undoStack().count();
        w.askOutline = [](QRgb) { return std::optional<OutlineOptions>(); };
        a->trigger();
        QCOMPARE(w.document()->undoStack().count(), steps);
    }

    void colorRampAddsToPalette()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        auto* a = w.findChild<QAction*>(QStringLiteral("color-ramp"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Gerar rampa de cores…"));
        QMenu* image = nullptr;
        for (QAction* m : w.menuBar()->actions())
            if (m->text() == QStringLiteral("Imagem"))
                image = m->menu();
        QVERIFY(image);
        const QList<QAction*> items = image->actions();
        QCOMPARE(items.at(items.indexOf(a) - 1)->objectName(), QStringLiteral("replace-color"));

        const QList<QRgb> before = w.document()->sprite().palette().colors();
        RampOptions asked;
        QRgb askedBase = 0;
        w.askRamp = [&](QRgb base) {
            askedBase = base;
            asked.base = qRgb(17, 140, 99); // longe das cores da paleta padrão
            return std::optional<RampOptions>(asked);
        };
        a->trigger();
        QCOMPARE(askedBase, w.swatches()->primary());
        const QList<QRgb> after = w.document()->sprite().palette().colors();
        QCOMPARE(after.size(), before.size() + 5);
        QCOMPARE(after.mid(before.size()), colorRamp(asked));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("5 cores adicionadas à paleta"));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Adicionar rampa"));

        a->trigger();
        QCOMPARE(w.document()->sprite().palette().colors().size(), after.size());
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("As cores já estão na paleta."));

        w.document()->undoStack().undo();
        QCOMPARE(w.document()->sprite().palette().colors(), before);

        // O botão do painel Paleta pede a mesma coisa.
        int calls = 0;
        w.askRamp = [&](QRgb) {
            ++calls;
            return std::optional<RampOptions>();
        };
        auto* ramp = w.findChild<QPushButton*>(QStringLiteral("rampButton"));
        QVERIFY(ramp);
        ramp->click();
        QCOMPARE(calls, 1);
    }

    void colorRampOnFullPalette()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        auto* a = w.findChild<QAction*>(QStringLiteral("color-ramp"));
        QVERIFY(a);
        // Paleta com 254 cores cinza-azuladas que a rampa verde não repete.
        QList<QRgb> colors;
        for (int i = 0; i < 254; ++i)
            colors.append(qRgb(i, i, 255));
        QVERIFY(setPaletteColors(*w.document(), colors, QStringLiteral("x")));
        RampOptions o;
        o.base = qRgb(17, 140, 99);
        w.askRamp = [&](QRgb) { return std::optional<RampOptions>(o); };
        a->trigger();
        QCOMPARE(w.document()->sprite().palette().colors().size(), 256);
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("2 cores adicionadas à paleta; ela chegou a 256 cores."));
        o.base = qRgb(200, 60, 20);
        a->trigger();
        QCOMPARE(w.document()->sprite().palette().colors().size(), 256);
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("A paleta está cheia (256 cores)."));
    }

    void sliceFromSelectionCreates()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        auto* a = w.findChild<QAction*>(QStringLiteral("slice-from-selection"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Nova slice da seleção"));
        auto* show = w.findChild<QAction*>(QStringLiteral("show-slices"));
        QVERIFY(show);
        show->setChecked(false);
        std::vector<SpriteSlice> seen;
        int seenCurrent = -2;
        w.askSpriteSlices = [&](const std::vector<SpriteSlice>& slices, int current) {
            seen = slices;
            seenCurrent = current;
            return std::optional<std::vector<SpriteSlice>>(slices);
        };
        w.document()->setSelection(QRect(2, 3, 4, 5));
        a->trigger();
        QCOMPARE(seen.size(), size_t(1));
        QCOMPARE(seenCurrent, 0);
        QCOMPARE(seen[0].bounds, QRect(2, 3, 4, 5));
        QCOMPARE(seen[0].name, QStringLiteral("Slice 1"));
        QCOMPARE(w.document()->sprite().slices().size(), size_t(1));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Nova slice"));
        QVERIFY(show->isChecked());
        QVERIFY(w.canvas()->slicesVisible());
        w.document()->undoStack().undo();
        QVERIFY(w.document()->sprite().slices().empty());
    }

    void sliceWithoutSelectionCoversSprite()
    {
        MainWindow w;
        std::vector<SpriteSlice> seen;
        w.askSpriteSlices = [&](const std::vector<SpriteSlice>& slices, int) {
            seen = slices;
            return std::optional<std::vector<SpriteSlice>>();
        };
        w.findChild<QAction*>(QStringLiteral("slice-from-selection"))->trigger();
        QCOMPARE(seen.size(), size_t(1));
        QCOMPARE(seen[0].bounds, QRect(QPoint(0, 0), w.document()->sprite().size()));
        QVERIFY(w.document()->sprite().slices().empty()); // cancelou
        QCOMPARE(w.document()->undoStack().count(), 0);

        SpriteSlice one;
        one.name = QStringLiteral("x");
        one.bounds = QRect(0, 0, 1, 1);
        w.document()->sprite().slices() = std::vector<SpriteSlice>(size_t(kMaxSlices), one);
        seen.clear();
        w.findChild<QAction*>(QStringLiteral("slice-from-selection"))->trigger();
        QVERIFY(seen.empty());
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Limite de 256 slices."));
    }

    void slicesDialogCancelChangesNothing()
    {
        MainWindow w;
        auto* a = w.findChild<QAction*>(QStringLiteral("slices"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Slices…"));
        int seenCurrent = -2;
        std::optional<std::vector<SpriteSlice>> answer;
        w.askSpriteSlices = [&](const std::vector<SpriteSlice>&, int current) {
            seenCurrent = current;
            return answer;
        };
        a->trigger();
        QCOMPARE(seenCurrent, -1);
        QCOMPARE(w.document()->undoStack().count(), 0);

        SpriteSlice s;
        s.name = QStringLiteral("pe");
        s.bounds = QRect(0, 0, 2, 2);
        QVERIFY(setSlices(*w.document(), {s}, QStringLiteral("Nova slice")));
        a->trigger();
        QCOMPARE(seenCurrent, 0);
        QCOMPARE(w.document()->undoStack().count(), 1);
        s.pivot = QPoint(1, 2);
        answer = std::vector<SpriteSlice>{s};
        a->trigger();
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Editar slices"));
        QCOMPARE(*w.document()->sprite().slices()[0].pivot, QPoint(1, 2));
    }

    void showSlicesToggle()
    {
        MainWindow w;
        auto* show = w.findChild<QAction*>(QStringLiteral("show-slices"));
        QVERIFY(show);
        QVERIFY(show->isCheckable());
        QVERIFY(show->isChecked());
        QVERIFY(w.canvas()->slicesVisible());
        show->setChecked(false);
        QVERIFY(!w.canvas()->slicesVisible());
    }

    void brushFromSelection()
    {
        MainWindow w;
        QVERIFY(showActive(w));
        auto* a = w.findChild<QAction*>(QStringLiteral("brush-from-selection"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Novo pincel da seleção"));
        QCOMPARE(a->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_B));

        a->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Selecione a área do pincel primeiro."));
        QCOMPARE(w.toolOptionsPanel()->options().brush.shape, BrushShape::Square);

        w.document()->setSelection(QRect(0, 0, 4, 4));
        a->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("A seleção está vazia."));
        QCOMPARE(w.toolOptionsPanel()->options().brush.shape, BrushShape::Square);

        const QRgb R = qRgba(255, 0, 0, 255);
        const QRgb B = qRgba(0, 0, 255, 255);
        Sprite& s = w.document()->sprite();
        s.ensureCel(0, 0).setPixel(2, 2, R);
        s.ensureCel(0, 0).setPixel(3, 3, B);
        w.document()->setSelection(QRect(1, 1, 5, 5));
        w.canvas()->setTool(Tool::Eraser);
        a->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Pincel personalizado: 2×2 px"));
        QCOMPARE(w.canvas()->tool(), Tool::Pencil);
        const BrushOptions brush = w.canvas()->toolOptions().brush;
        QCOMPARE(brush.shape, BrushShape::Custom);
        QCOMPARE(brush.image.size(), QSize(2, 2));
        QCOMPARE(brush.image.pixel(0, 0), R);
        QCOMPARE(brush.image.pixel(1, 1), B);
        QCOMPARE(w.toolOptionsPanel()->options().brush, brush);

        w.document()->setSelection(QRegion());
        QTest::mouseClick(w.canvas(), Qt::LeftButton, {}, at(w, {10, 10}));
        QCOMPARE(s.cel(0, 0).pixel(10, 10), R);
        QCOMPARE(s.cel(0, 0).pixel(11, 11), B);
        QCOMPARE(s.cel(0, 0).pixel(11, 10), 0u);
    }

    void rotateAnyAngleAction()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        auto* a = w.findChild<QAction*>(QStringLiteral("rotate-any"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Girar…"));
        QMenu* image = nullptr;
        for (QAction* m : w.menuBar()->actions())
            if (m->text() == QStringLiteral("Imagem"))
                image = m->menu();
        QVERIFY(image);
        const QList<QAction*> items = image->actions();
        QCOMPARE(items.at(items.indexOf(a) - 1)->text(), QStringLiteral("Girar 90° anti-horário"));

        // Cel vazia: nada a girar, não pergunta.
        bool askedEmpty = false;
        w.askRotate = [&](const QImage&) {
            askedEmpty = true;
            return std::optional<RotateOptions>();
        };
        QVERIFY(w.document()->sprite().cel(0, 0).isNull());
        a->trigger();
        QVERIFY(!askedEmpty);
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Nada para girar nesta cel."));

        const QRgb R = qRgba(255, 0, 0, 255);
        Sprite& s = w.document()->sprite();
        for (int x = 4; x < 12; ++x)
            s.ensureCel(0, 0).setPixel(x, 6, R);
        w.document()->setSelection(QRect(4, 4, 8, 5));
        QImage asked;
        std::optional<RotateOptions> answer;
        w.askRotate = [&](const QImage& content) {
            asked = content;
            return answer;
        };
        const QImage before = s.cel(0, 0);
        const int steps = w.document()->undoStack().count();
        a->trigger(); // cancelar
        QCOMPARE(asked, copySelection(*w.document(), 0, 0));
        QCOMPARE(s.cel(0, 0), before);
        QCOMPARE(w.document()->undoStack().count(), steps);

        answer = RotateOptions{45, RotateMethod::RotSprite};
        a->trigger();
        QVERIFY(s.cel(0, 0) != before);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Girar 45°"));
        w.document()->undoStack().undo();
        QCOMPARE(s.cel(0, 0), before);

        // Camada travada: não pergunta e explica.
        s.layer(0).locked = true;
        asked = QImage();
        a->trigger();
        QVERIFY(asked.isNull());
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("Esta camada não pode ser editada (oculta, travada ou de referência)."));
    }

    void replaceColorActionRecolors()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        auto* a = w.findChild<QAction*>(QStringLiteral("replace-color"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Trocar cor…"));
        QCOMPARE(a->shortcut(), QKeySequence(Qt::SHIFT | Qt::Key_R));
        QMenu* image = nullptr;
        for (QAction* m : w.menuBar()->actions())
            if (m->text() == QStringLiteral("Imagem"))
                image = m->menu();
        QVERIFY(image);
        const QList<QAction*> items = image->actions();
        const int at = items.indexOf(a);
        QVERIFY(at > 0);
        QCOMPARE(items.at(at - 1)->objectName(), QStringLiteral("outline"));

        const QRgb R = qRgba(255, 0, 0, 255);
        const QRgb B = qRgba(0, 0, 255, 255);
        Sprite& s = w.document()->sprite();
        s.addFrame();
        w.document()->notifyFramesChanged();
        s.ensureCel(0, 0).setPixel(1, 1, R);
        s.ensureCel(0, 1).setPixel(2, 2, R);
        QRgb askedFrom = 0, askedTo = 0;
        w.askReplaceColor = [&](QRgb from, QRgb to) {
            askedFrom = from;
            askedTo = to;
            ColorReplaceOptions o;
            o.from = R;
            o.to = B;
            o.scope = ReplaceScope::Layer;
            return std::optional<ColorReplaceOptions>(o);
        };
        const int steps = w.document()->undoStack().count();
        a->trigger();
        auto* swatches = w.findChild<ColorSwatches*>();
        QCOMPARE(askedFrom, swatches->primary());
        QCOMPARE(askedTo, swatches->secondary());
        QCOMPARE(s.cel(0, 0).pixel(1, 1), B);
        QCOMPARE(s.cel(0, 1).pixel(2, 2), B);
        QCOMPARE(w.document()->undoStack().count(), steps + 1);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Trocar cor"));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("2 pixels trocados"));

        a->trigger(); // não sobrou vermelho
        QCOMPARE(w.document()->undoStack().count(), steps + 1);
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Nenhum pixel com essa cor."));

        w.askReplaceColor = [](QRgb, QRgb) { return std::optional<ColorReplaceOptions>(); };
        w.statusBar()->clearMessage();
        a->trigger();
        QCOMPARE(w.document()->undoStack().count(), steps + 1);
        QVERIFY(w.statusBar()->currentMessage().isEmpty());
    }

    void lospecImportReplacesPalette()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.body = "{\"name\":\"PICO-8\",\"colors\":[\"000000\",\"1D2B53\"]}";
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.lospecFetcher()->setBaseUrl(server.base());
        w.askLospecSlug = [] { return QStringLiteral("pico-8"); };
        auto* a = w.findChild<QAction*>(QStringLiteral("lospec-palette"));
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Importar paleta do Lospec…"));
        bool inFile = false;
        for (QAction* m : w.menuBar()->actions())
            if (m->text() == QStringLiteral("Arquivo") && m->menu()->actions().contains(a))
                inFile = true;
        QVERIFY(inFile);
        a->trigger();
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("Baixando")));
        QTRY_COMPARE_WITH_TIMEOUT(w.document()->sprite().palette().colors(),
                                  (QList<QRgb>{0xff000000u, 0xff1d2b53u}), 5000);
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Importar paleta do Lospec"));
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Paleta \"PICO-8\" importada (2 cores)"));
        QVERIFY(errors.isEmpty());
        QCOMPARE(server.paths, QStringList{QStringLiteral("/p/pico-8.json")});
    }

    void lospecErrorShown()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.status = 404;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        const QList<QRgb> before = w.document()->sprite().palette().colors();
        w.lospecFetcher()->setBaseUrl(server.base());
        w.askLospecSlug = [] { return QStringLiteral("nada"); };
        w.findChild<QAction*>(QStringLiteral("lospec-palette"))->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(errors.size(), 1, 5000);
        QCOMPARE(errors.first(), QStringLiteral("Não achei a paleta \"nada\" no Lospec."));
        QCOMPARE(w.document()->sprite().palette().colors(), before);
        // Cancelar o diálogo não pede nada.
        w.askLospecSlug = [] { return QString(); };
        w.findChild<QAction*>(QStringLiteral("lospec-palette"))->trigger();
        QVERIFY(!w.lospecFetcher()->isBusy());
    }

    void lospecCancelledByNewDocument()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.respond = false;
        MainWindow w;
        hook(w, QMessageBox::Discard);
        w.lospecFetcher()->setBaseUrl(server.base());
        w.askLospecSlug = [] { return QStringLiteral("pico-8"); };
        w.findChild<QAction*>(QStringLiteral("lospec-palette"))->trigger();
        QVERIFY(w.lospecFetcher()->isBusy());
        QVERIFY(w.newSprite(NewSpriteOptions{}));
        QVERIFY(!w.lospecFetcher()->isBusy());
        QTest::qWait(200);
        QVERIFY(errors.isEmpty());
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

    static ShortcutEntry entryFor(const QList<ShortcutEntry>& entries, const QString& id)
    {
        for (const ShortcutEntry& e : entries)
            if (e.id == id)
                return e;
        return {};
    }

    void customShortcutApplies()
    {
        QSettings().remove(QStringLiteral("shortcuts"));
        {
            MainWindow w;
            hook(w, QMessageBox::Discard);
            QStringList edit;
            for (QAction* a : findAction(&w, QStringLiteral("Editar"))->menu()->actions())
                if (!a->isSeparator())
                    edit << a->text();
            QCOMPARE(edit.value(edit.indexOf(QStringLiteral("Preferências…")) + 1), QStringLiteral("Atalhos de teclado…"));
            QList<ShortcutEntry> seen;
            w.askShortcuts = [&](const QList<ShortcutEntry>& entries) -> std::optional<QList<ShortcutEntry>> {
                seen = entries;
                return std::nullopt;
            };
            findAction(&w, QStringLiteral("Atalhos de teclado…"))->trigger();
            QCOMPARE(entryFor(seen, QStringLiteral("Ferramentas › Lápis")).current, QList<QKeySequence>{QKeySequence(Qt::Key_B)});
            QCOMPARE(entryFor(seen, QStringLiteral("Arquivo › Novo…")).defaults,
                     QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_N)});
            QCOMPARE(entryFor(seen, QStringLiteral("Imagem › Trocar cor…")).defaults,
                     QList<QKeySequence>{QKeySequence(Qt::SHIFT | Qt::Key_R)});
            QVERIFY(!entryFor(seen, QStringLiteral("Cores › Trocar cores")).id.isEmpty());
            for (const ShortcutEntry& e : seen)
                QVERIFY2(!e.id.startsWith(QStringLiteral("Arquivo › Abrir recente")), qPrintable(e.id));
            QCOMPARE(findAction(&w, QStringLiteral("Lápis"))->shortcut(), QKeySequence(Qt::Key_B)); // Cancelar

            w.askShortcuts = [](QList<ShortcutEntry> entries) -> std::optional<QList<ShortcutEntry>> {
                for (ShortcutEntry& e : entries)
                    if (e.id == QStringLiteral("Ferramentas › Lápis"))
                        e.current = {QKeySequence(Qt::Key_P)};
                return entries;
            };
            findAction(&w, QStringLiteral("Atalhos de teclado…"))->trigger();
            QCOMPARE(findAction(&w, QStringLiteral("Lápis"))->shortcut(), QKeySequence(Qt::Key_P));
            QCOMPARE(findAction(&w, QStringLiteral("Lápis"))->toolTip(), QStringLiteral("Lápis (P)"));
            QCOMPARE(QSettings().value(QStringLiteral("shortcuts/Ferramentas › Lápis")).toString(), QStringLiteral("P"));
        }
        MainWindow again;
        hook(again, QMessageBox::Discard);
        QCOMPARE(findAction(&again, QStringLiteral("Lápis"))->shortcut(), QKeySequence(Qt::Key_P));
        QCOMPARE(findAction(&again, QStringLiteral("Lápis"))->toolTip(), QStringLiteral("Lápis (P)"));
        QCOMPARE(findAction(&again, QStringLiteral("Seleção"))->toolTip(),
                 QStringLiteral("Seleção retangular (M) — Shift soma, Alt tira"));
        QSettings().remove(QStringLiteral("shortcuts"));
    }

    void unknownSavedShortcutIgnored()
    {
        QSettings settings;
        settings.remove(QStringLiteral("shortcuts"));
        settings.setValue(QStringLiteral("shortcuts/Arquivo › Não existe"), QStringLiteral("Ctrl+K"));
        settings.setValue(QStringLiteral("shortcuts/Arquivo › Novo…"), QStringLiteral("Ctrl+Alt+N"));
        settings.sync();
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QCOMPARE(findAction(&w, QStringLiteral("Novo…"))->shortcut(), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N));
        settings.remove(QStringLiteral("shortcuts"));
    }

    void undoKeepsShortcutId()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        paint(*w.document(), {1, 1}, {2, 2});
        const QString undoText = findAction(&w, QStringLiteral("Editar"))->menu()->actions().first()->text();
        QVERIFY2(undoText.startsWith(QStringLiteral("Desfazer ")), qPrintable(undoText)); // o texto mudou
        QList<ShortcutEntry> seen;
        w.askShortcuts = [&](const QList<ShortcutEntry>& entries) -> std::optional<QList<ShortcutEntry>> {
            seen = entries;
            return std::nullopt;
        };
        findAction(&w, QStringLiteral("Atalhos de teclado…"))->trigger();
        QCOMPARE(entryFor(seen, QStringLiteral("Editar › Desfazer")).defaults,
                 QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_Z)});
    }

    void linkedFrameActions()
    {
        MainWindow w;
        hook(w, QMessageBox::Discard);
        QVERIFY(showActive(w));
        QStringList menu;
        for (QAction* a : findAction(&w, QStringLiteral("Quadro"))->menu()->actions())
            menu << (a->isSeparator() ? QStringLiteral("—") : a->text());
        QCOMPARE(menu.mid(0, 8), (QStringList{"Novo quadro", "Duplicar quadro", "Duplicar quadro ligado",
                                              "Apagar quadro", "—", "Ligar cels", "Desligar cels", "—"}));
        Sprite& sp = w.document()->sprite();
        paint(*w.document(), {2, 2}, {2, 2});
        findAction(&w, QStringLiteral("Duplicar quadro ligado"))->trigger();
        QCOMPARE(sp.frameCount(), 2);
        QCOMPARE(w.timelinePanel()->currentFrame(), 1);
        QVERIFY(sp.sameCel(0, 0, 1));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Duplicar quadro ligado"));

        findAction(&w, QStringLiteral("Desligar cels"))->trigger(); // só o quadro 1 selecionado: ganha a cópia
        QVERIFY(!sp.sameCel(0, 0, 1));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Desligar cels"));
        findAction(&w, QStringLiteral("Desligar cels"))->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Essas cels não estão ligadas."));
        findAction(&w, QStringLiteral("Ligar cels"))->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Selecione dois ou mais quadros na timeline."));
        QVERIFY(!sp.sameCel(0, 0, 1));

        TimelinePanel* t = w.timelinePanel();
        auto* grid = t->findChild<QWidget*>(QStringLiteral("timelineGrid"));
        QTest::mouseClick(grid, Qt::LeftButton, Qt::ShiftModifier, t->headerRect(0).center());
        QCOMPARE(t->selectedFrames(), QList<int>({0, 1}));
        sp.layer(0).locked = true;
        findAction(&w, QStringLiteral("Ligar cels"))->trigger();
        QCOMPARE(w.statusBar()->currentMessage(),
                 QStringLiteral("Esta camada não pode ser editada (oculta, travada ou de referência)."));
        QVERIFY(!sp.sameCel(0, 0, 1));
        sp.layer(0).locked = false;
        findAction(&w, QStringLiteral("Ligar cels"))->trigger();
        QVERIFY(sp.sameCel(0, 0, 1));
        QCOMPARE(w.document()->undoStack().undoText(), QStringLiteral("Ligar cels"));
        findAction(&w, QStringLiteral("Ligar cels"))->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Essas cels já estão ligadas."));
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
        drawDemo(w);
        Document& doc = *w.document();
        QVERIFY(w.grab().save(out));

        // Exportações do mesmo sprite ao lado da captura.
        const QString base = out.left(out.lastIndexOf(QLatin1Char('.')));
        QString error;
        ExportOptions options;
        options.scale = 4;
        QVERIFY2(exportSpritesheet(doc.sprite(), base + QStringLiteral("-sheet.png"), options,
                                   SheetOptions{SheetLayout::Row, 4, 2}, &error),
                 qPrintable(error));
        QVERIFY2(exportGif(doc.sprite(), base + QStringLiteral(".gif"), options, &error), qPrintable(error));
    }

    // ---- Estúdio de Animação ----

    static MainWindowOptions studioOptions(bool touch = false)
    {
        MainWindowOptions o;
        o.memoryKeyStore = true;
        o.touch = touch;
        return o;
    }
    // Liga o Estúdio da janela ao PixelLab falso, com chave, e pinta um personagem 8×12 no quadro 0.
    static void prepareStudio(MainWindow& w, TestApiServer& server, QList<TestApiServer::Reply> polls)
    {
        server.on(QStringLiteral("GET /v2/balance"), {{200, kStudioBalance}});
        server.on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kStudioSubmitted}});
        server.on(QStringLiteral("GET /v2/background-jobs/j1"), std::move(polls));
        server.on(QStringLiteral("DELETE /v2/background-jobs/j1"), {{200, "{}"}});
        w.pixelLab()->setBaseUrl(server.base());
        w.pixelLab()->setPollInterval(20);
        w.apiKeys()->setKey(QStringLiteral("pl-k"));
        w.studio()->confirmCost = [](const QString&) { return true; };
        w.studio()->showError = [](const QString& m) { QFAIL(qPrintable(m)); };
        Document& doc = *w.document();
        for (int y = 10; y < 22; ++y)
            paint(doc, {12, y}, {19, y});
    }
    // Mostra a janela no modo Animar (o quadro base do Estúdio se atualiza com ele à vista) e pede "andar".
    static void startWalk(MainWindow& w)
    {
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.setStudioMode(true);
        w.studio()->findChild<QToolButton*>(QStringLiteral("studio-action-andar"))->click();
        auto* gen = w.studio()->findChild<QPushButton*>(QStringLiteral("studio-generate-ai"));
        QVERIFY2(gen->isEnabled(), qPrintable(w.studio()->findChild<QLabel*>(QStringLiteral("studio-ai-reason"))->text()));
        gen->click();
    }
    static void makeTake(MainWindow& w, TestApiServer& server)
    {
        prepareStudio(w, server, {{200, studioCompletedJob()}});
        startWalk(w);
        QTRY_COMPARE(int(w.studio()->takes().size()), 1);
    }

    void studioModeSwapsCentralAndRestores()
    {
        MainWindow w(nullptr, studioOptions());
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QList<QDockWidget*> docks;
        for (QDockWidget* d : w.findChildren<QDockWidget*>())
            if (d->isVisible())
                docks << d;
        QVERIFY(!docks.isEmpty());
        QCOMPARE(w.centralWidget(), w.canvas());
        QVERIFY(!w.studioMode());
        QVERIFY(!w.studio()->isVisible());

        w.setStudioMode(true);
        QVERIFY(w.studioMode());
        QCOMPARE(w.centralWidget(), w.studio());
        QVERIFY(w.studio()->isVisible());
        QVERIFY(!w.canvas()->isVisible());
        QCOMPARE(w.findChild<CanvasView*>(), w.canvas()); // o canvas continua da janela
        for (QDockWidget* d : w.findChildren<QDockWidget*>())
            QVERIFY2(!d->isVisible(), qPrintable(d->objectName()));
        for (QToolBar* t : w.findChildren<QToolBar*>())
            QVERIFY2(!t->isVisible(), qPrintable(t->objectName()));

        w.setStudioMode(false);
        QVERIFY(!w.studioMode());
        QCOMPARE(w.centralWidget(), w.canvas());
        QVERIFY(w.canvas()->isVisible());
        QVERIFY(!w.studio()->isVisible());
        QCOMPARE(w.findChild<AnimationStudio*>(), w.studio());
        for (QDockWidget* d : docks)
            QVERIFY2(d->isVisible(), qPrintable(d->objectName()));
        QVERIFY(w.findChild<QToolBar*>()->isVisible());
        QCOMPARE(w.focusWidget(), w.canvas());
    }

    void touchStudioSwapsShell()
    {
        MainWindow w(nullptr, studioOptions(true));
        showAt(w, {900, 700});
        TouchShell* shell = shellOf(w);
        QVERIFY(shell);
        QVERIFY(!w.menuBar()->isVisible());
        w.setStudioMode(true);
        QCOMPARE(w.centralWidget(), w.studio());
        QVERIFY(!shell->isVisible());
        QVERIFY(w.menuBar()->isVisible()); // os botões Desenhar | Animar ficam na barra de menus
        w.setStudioMode(false);
        QCOMPARE(w.centralWidget(), shell);
        QVERIFY(shell->isVisible());
        QVERIFY(!w.menuBar()->isVisible());
    }

    void f6TogglesStudio()
    {
        MainWindow w(nullptr, studioOptions());
        QVERIFY(showActive(w));
        auto* action = w.findChild<QAction*>(QStringLiteral("studio-action"));
        QVERIFY(action);
        QCOMPARE(action->text(), QStringLiteral("Estúdio de Animação"));
        QVERIFY(action->isCheckable());
        QCOMPARE(action->shortcut(), QKeySequence(Qt::Key_F6));
        QStringList menus;
        for (QAction* m : w.menuBar()->actions())
            menus << QString(m->text()).remove(QLatin1Char('&'));
        QVERIFY(menus.contains(QStringLiteral("Janela")));
        QCOMPARE(menus.indexOf(QStringLiteral("Janela")) + 1, menus.indexOf(QStringLiteral("Ajuda")));

        QTest::keyClick(QApplication::focusWidget(), Qt::Key_F6);
        QVERIFY(w.studioMode());
        QVERIFY(action->isChecked());
        QTest::keyClick(QApplication::focusWidget() ? QApplication::focusWidget() : &w, Qt::Key_F6);
        QVERIFY(!w.studioMode());
        QVERIFY(!action->isChecked());

        QList<ShortcutEntry> seen;
        w.askShortcuts = [&](const QList<ShortcutEntry>& entries) -> std::optional<QList<ShortcutEntry>> {
            seen = entries;
            return std::nullopt;
        };
        findAction(&w, QStringLiteral("Atalhos de teclado…"))->trigger();
        QCOMPARE(entryFor(seen, QStringLiteral("Janela › Estúdio de Animação")).defaults,
                 QList<QKeySequence>{QKeySequence(Qt::Key_F6)});
    }

    void modeButtonsFollow()
    {
        MainWindow w(nullptr, studioOptions());
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto* draw = w.findChild<QToolButton*>(QStringLiteral("mode-draw"));
        auto* animate = w.findChild<QToolButton*>(QStringLiteral("mode-animate"));
        auto* theme = w.findChild<QToolButton*>(QStringLiteral("themeButton"));
        auto* action = w.findChild<QAction*>(QStringLiteral("studio-action"));
        QVERIFY(draw && animate && theme && action);
        QCOMPARE(draw->text(), QStringLiteral("Desenhar"));
        QCOMPARE(animate->text(), QStringLiteral("Animar"));
        QVERIFY(draw->isVisible() && animate->isVisible() && theme->isVisible());
        const auto x = [&w](QWidget* b) { return b->mapTo(&w, QPoint()).x(); };
        QVERIFY(x(draw) < x(animate));
        QVERIFY(x(animate) < x(theme));
        QVERIFY(x(draw) > w.width() / 2); // canto direito
        QVERIFY(draw->isChecked() && !animate->isChecked());

        animate->click();
        QVERIFY(w.studioMode());
        QVERIFY(animate->isChecked() && !draw->isChecked() && action->isChecked());
        animate->click(); // exclusivos: clicar no marcado não sai
        QVERIFY(w.studioMode());
        QVERIFY(animate->isChecked());
        draw->click();
        QVERIFY(!w.studioMode());
        QVERIFY(draw->isChecked() && !animate->isChecked() && !action->isChecked());
        action->trigger();
        QVERIFY(w.studioMode());
        QVERIFY(animate->isChecked() && !draw->isChecked());
        w.setStudioMode(false);
        QVERIFY(draw->isChecked() && !animate->isChecked() && !action->isChecked());
    }

    void studioGetsNewDocument()
    {
        MainWindow w(nullptr, studioOptions());
        TestApiServer server;
        QVERIFY(server.listen());
        makeTake(w, server);
        w.askSaveChanges = [](const QString&) { return QMessageBox::Discard; };
        w.askDiscardStudioWork = [] { return true; };
        QVERIFY(w.newSprite(NewSpriteOptions{}));
        QVERIFY(w.studio()->takes().empty());
        QVERIFY(!w.studio()->hasPendingWork());
        // O Estúdio trabalha no documento novo: o quadro base vazio bloqueia a IA.
        w.studio()->findChild<QToolButton*>(QStringLiteral("studio-action-andar"))->setChecked(true);
        QVERIFY(!w.studio()->findChild<QPushButton*>(QStringLiteral("studio-generate-ai"))->isEnabled());
        QVERIFY(w.studio()->findChild<QLabel*>(QStringLiteral("studio-ai-reason"))->text().contains(QStringLiteral("vazio")));
    }

    void pendingWorkAsksBeforeNew()
    {
        MainWindow w(nullptr, studioOptions());
        TestApiServer server;
        QVERIFY(server.listen());
        makeTake(w, server);
        int asked = 0;
        bool discard = false;
        w.askDiscardStudioWork = [&] {
            ++asked;
            return discard;
        };
        w.askSaveChanges = [](const QString&) { return QMessageBox::Discard; };
        Document* before = w.document();
        QVERIFY(!w.newSprite(NewSpriteOptions{}));
        QCOMPARE(asked, 1);
        QCOMPARE(w.document(), before);
        QCOMPARE(int(w.studio()->takes().size()), 1);

        discard = true;
        QVERIFY(w.newSprite(NewSpriteOptions{}));
        QCOMPARE(asked, 2);
        QVERIFY(w.studio()->takes().empty());
        QVERIFY(w.newSprite(NewSpriteOptions{})); // nada pendente: não pergunta
        QCOMPARE(asked, 2);
    }

    void discardCancelsGeneration()
    {
        MainWindow w(nullptr, studioOptions());
        TestApiServer server;
        QVERIFY(server.listen());
        prepareStudio(w, server, {{200, kStudioProcessing}});
        startWalk(w);
        QTRY_VERIFY(server.count(QStringLiteral("GET /v2/background-jobs/j1")) >= 1);
        QVERIFY(w.studio()->hasPendingWork());
        w.askSaveChanges = [](const QString&) { return QMessageBox::Discard; };
        int asked = 0;
        w.askDiscardStudioWork = [&] {
            ++asked;
            return true;
        };
        QVERIFY(w.newSprite(NewSpriteOptions{}));
        QCOMPARE(asked, 1);
        QTRY_COMPARE(server.count(QStringLiteral("DELETE /v2/background-jobs/j1")), 1);
        QVERIFY(!w.studio()->hasPendingWork());
    }

    void framesAddedMovesTimeline()
    {
        MainWindow w(nullptr, studioOptions());
        TestApiServer server;
        QVERIFY(server.listen());
        makeTake(w, server);
        QVERIFY(w.studioMode());
        QCOMPARE(w.document()->sprite().frameCount(), 1);
        w.studio()->findChild<QPushButton*>(QStringLiteral("studio-add"))->click();
        QCOMPARE(w.document()->sprite().frameCount(), 3);
        QCOMPARE(w.timelinePanel()->currentFrame(), 1);
        QCOMPARE(w.canvas()->currentFrame(), 1);
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("Animação 'andar' adicionada (2 quadros)."));
        QVERIFY(w.studio()->takes().empty());
    }

    void studioUsesCurrentLayer()
    {
        MainWindow w(nullptr, studioOptions());
        TestApiServer server;
        QVERIFY(server.listen());
        makeTake(w, server);
        w.setStudioMode(false);
        QTest::mouseClick(w.layersPanel()->findChild<QPushButton*>(QStringLiteral("addLayerButton")), Qt::LeftButton);
        QCOMPARE(w.document()->sprite().layerCount(), 2);
        QCOMPARE(w.layersPanel()->currentLayer(), 1);
        w.setStudioMode(true);
        w.studio()->findChild<QPushButton*>(QStringLiteral("studio-add"))->click();
        QCOMPARE(w.document()->sprite().layerCount(), 2); // foi para a camada atual, sem criar "Animação"
        QVERIFY(!w.document()->sprite().cel(1, 1).isNull());
        QVERIFY(w.document()->sprite().cel(0, 1).isNull());
    }

    void keyButtonOpensAiPreferences()
    {
        MainWindow w(nullptr, studioOptions());
        QString tab;
        int opened = 0;
        w.execPreferences = [&](PreferencesDialog& d) {
            ++opened;
            auto* tabs = d.findChild<QTabWidget*>();
            tab = tabs ? tabs->tabText(tabs->currentIndex()) : QString();
            d.findChild<QLineEdit*>(QStringLiteral("ai-key"))->setText(QStringLiteral("  pl-nova\n"));
            d.accept();
            return int(QDialog::Accepted);
        };
        w.studio()->findChild<QPushButton*>(QStringLiteral("studio-key"))->click();
        QCOMPARE(opened, 1);
        QCOMPARE(tab, QStringLiteral("IA"));
        QCOMPARE(w.apiKeys()->key(), QStringLiteral("pl-nova"));
        // Preferências pelo menu também têm a aba IA (abre na Aparência).
        bool hasKeyField = false;
        w.execPreferences = [&](PreferencesDialog& d) {
            ++opened;
            auto* tabs = d.findChild<QTabWidget*>();
            tab = tabs ? tabs->tabText(tabs->currentIndex()) : QString();
            hasKeyField = d.findChild<QLineEdit*>(QStringLiteral("ai-key")) != nullptr;
            return int(QDialog::Rejected);
        };
        findAction(&w, QStringLiteral("Preferências…"))->trigger();
        QCOMPARE(opened, 2);
        QVERIFY(hasKeyField);
        QCOMPARE(tab, QStringLiteral("Aparência"));
    }

    void balanceFetchedOnlyInStudio()
    {
        MainWindow w(nullptr, studioOptions());
        TestApiServer server;
        QVERIFY(server.listen());
        server.on(QStringLiteral("GET /v2/balance"), {{200, kStudioBalance}});
        w.pixelLab()->setBaseUrl(server.base());
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.apiKeys()->setKey(QStringLiteral("pl-k"));
        QTest::qWait(100);
        QCOMPARE(server.count(QStringLiteral("GET /v2/balance")), 0); // quem só desenha não fala com o PixelLab
        w.setStudioMode(true);
        QTRY_COMPARE(server.count(QStringLiteral("GET /v2/balance")), 1);
        QCOMPARE(server.requests.last().headers.value("authorization"), QByteArray("Bearer pl-k"));
    }

    void closingInStudioKeepsDockLayout()
    {
        {
            MainWindow w(nullptr, studioOptions());
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            w.setStudioMode(true);
            QVERIFY(w.close());
        }
        MainWindow w(nullptr, studioOptions());
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(!w.studioMode());
        QVERIFY(w.findChild<QToolBar*>()->isVisible());
        QVERIFY(w.timelinePanel()->isVisible());
        QVERIFY(w.layersPanel()->isVisible());
    }

    void screenshotThemes()
    {
        const QString dir = qEnvironmentVariable("ARTLAB_SCREENSHOT_DIR");
        if (dir.isEmpty())
            QSKIP("defina ARTLAB_SCREENSHOT_DIR=<pasta> para gerar as capturas dos temas");
        MainWindow w;
        w.resize(1280, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        drawDemo(w);
        for (const char* id : {"cripta", "grimorio"}) {
            w.themes()->setTheme(QLatin1String(id));
            QTest::qWait(400);
            QVERIFY(w.grab().save(dir + QStringLiteral("/%1.png").arg(QLatin1String(id))));
        }
        w.setStudioMode(true); // modo Animar, sem chave
        for (const char* id : {"cripta", "grimorio"}) {
            w.themes()->setTheme(QLatin1String(id));
            QTest::qWait(400);
            QVERIFY(w.grab().save(dir + QStringLiteral("/janela-estudio-%1.png").arg(QLatin1String(id))));
        }
    }

    void skeletonSavedWithProject()
    {
        TestApiServer server;
        QVERIFY(server.listen());
        MainWindow w(nullptr, studioOptions());
        hook(w, QMessageBox::Cancel);
        prepareStudio(w, server, {});
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.setStudioMode(true);
        auto* def = w.studio()->findChild<QPushButton*>(QStringLiteral("skeleton-default"));
        QVERIFY(def->isEnabled());
        def->click();
        QVERIFY(w.document()->sprite().skeleton().has_value());
        const SpriteSkeleton s = *w.document()->sprite().skeleton();
        const QString path = tmp.filePath(QStringLiteral("esqueleto.pxa"));
        QVERIFY(w.saveTo(path));
        QVERIFY(w.newSprite(NewSpriteOptions{8, 8, std::nullopt}));
        QVERIFY(!w.studio()->findChild<QToolButton*>(QStringLiteral("skeleton-move"))->isEnabled());
        QVERIFY(w.openFile(path));
        QVERIFY(w.document()->sprite().skeleton().has_value());
        QVERIFY(*w.document()->sprite().skeleton() == s);
        QVERIFY(w.studio()->findChild<QToolButton*>(QStringLiteral("skeleton-move"))->isEnabled());
        QVERIFY(errors.isEmpty());
    }
};

QTEST_MAIN(TstMainWindow)
#include "tst_mainwindow.moc"
