#include <QtTest>

#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>

#include "Document.h"
#include "Sprite.h"
#include "StrokeSession.h"
#include "TilemapDialogs.h"
#include "TilemapOps.h"
#include "TilesetPanel.h"

namespace {

QImage solid(QRgb color)
{
    QImage img(8, 8, QImage::Format_ARGB32);
    img.fill(color);
    return img;
}

// Documento 16×8 com a camada 1 de tilemap (peça 8×8) e duas peças, a 0 carimbada na célula (0,0).
std::unique_ptr<Document> mapDoc()
{
    auto doc = std::make_unique<Document>(Sprite::create(16, 8));
    addTilemapLayer(*doc, 0, QSize(8, 8));
    addTile(*doc, solid(qRgb(255, 0, 0)));
    addTile(*doc, solid(qRgb(0, 0, 255)));
    TilemapStroke stamp(*doc, 1);
    stamp.stampTile(QPoint(0, 0), 0);
    stamp.finish(QStringLiteral("Carimbar peça"));
    return doc;
}

QRgb iconCenter(QListWidget* list, int row)
{
    const QPixmap pm = list->item(row)->icon().pixmap(list->iconSize());
    const QImage img = pm.toImage();
    return img.pixel(img.width() / 2, img.height() / 2);
}

} // namespace

class TstTilesetPanel : public QObject
{
    Q_OBJECT
private slots:
    void listsTilesAndFollowsDocument()
    {
        auto doc = mapDoc();
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        auto* list = panel.findChild<QListWidget*>(QStringLiteral("tileList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        QCOMPARE(iconCenter(list, 1), qRgb(0, 0, 255));
        addTile(*doc, solid(qRgb(0, 255, 0)));
        QCOMPARE(list->count(), 3);
        doc->undoStack().undo();
        QCOMPARE(list->count(), 2);
        panel.setDocument(nullptr);
        QCOMPARE(list->count(), 0);
    }

    void iconsFollowTilePixels()
    {
        auto doc = mapDoc();
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        auto* list = panel.findChild<QListWidget*>(QStringLiteral("tileList"));
        StrokeSession stroke(*doc, 1, 0, qRgb(0, 255, 0), StrokeSession::Mode::Paint, {});
        for (int x = 0; x < 8; ++x)
            for (int y = 0; y < 8; ++y)
                stroke.addPoint(QPoint(x, y));
        stroke.finish();
        QTRY_COMPARE(iconCenter(list, 0), qRgb(0, 255, 0));
    }

    void addAndDeleteButtons()
    {
        auto doc = mapDoc();
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        auto* list = panel.findChild<QListWidget*>(QStringLiteral("tileList"));
        QSignalSpy chosen(&panel, &TilesetPanel::tileChosen);
        panel.findChild<QPushButton*>(QStringLiteral("tileAdd"))->click();
        QCOMPARE(list->count(), 3);
        QCOMPARE(list->currentRow(), 2);
        QVERIFY(!chosen.isEmpty());
        QCOMPARE(chosen.last().at(0).toInt(), 2);
        QCOMPARE(panel.currentTile(), 2);
        list->setCurrentRow(0);
        QCOMPARE(chosen.last().at(0).toInt(), 0);
        panel.findChild<QPushButton*>(QStringLiteral("tileDelete"))->click();
        QCOMPARE(list->count(), 2);
        QCOMPARE(doc->sprite().layer(1).tilemap->cells[0], -1); // a célula com a peça apagada ficou vazia
    }

    void requestButtonsEmit()
    {
        auto doc = mapDoc();
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        QSignalSpy import(&panel, &TilesetPanel::importRequested);
        QSignalSpy terrain(&panel, &TilesetPanel::terrainRequested);
        QSignalSpy fromSelection(&panel, &TilesetPanel::tileFromSelectionRequested);
        panel.findChild<QPushButton*>(QStringLiteral("tileImport"))->click();
        panel.findChild<QPushButton*>(QStringLiteral("terrainAdd"))->click();
        auto* fromSel = panel.findChild<QPushButton*>(QStringLiteral("tileFromSelection"));
        QVERIFY(!fromSel->isEnabled()); // sem seleção
        doc->setSelection(QRect(0, 0, 4, 4));
        QVERIFY(fromSel->isEnabled());
        fromSel->click();
        QCOMPARE(import.count(), 1);
        QCOMPARE(terrain.count(), 1);
        QCOMPARE(fromSelection.count(), 1);
    }

    void terrainListEmitsChoice()
    {
        auto doc = mapDoc();
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        auto* terrains = panel.findChild<QListWidget*>(QStringLiteral("terrainList"));
        QVERIFY(terrains);
        QCOMPARE(terrains->count(), 0);
        QSignalSpy chosen(&panel, &TilesetPanel::terrainChosen);
        addTerrain(*doc, 1, QStringLiteral("Grama"), qRgb(0, 200, 0));
        QCOMPARE(terrains->count(), 1);
        QCOMPARE(terrains->item(0)->text(), QStringLiteral("Grama"));
        QCOMPARE(panel.currentTerrain(), 0); // o primeiro terreno já fica escolhido
        QVERIFY(!chosen.isEmpty());
        QCOMPARE(chosen.last().at(0).toInt(), 0);
    }

    void buttonsDisabledWithoutTilemap()
    {
        auto doc = std::make_unique<Document>(Sprite::create(16, 16));
        TilesetPanel panel;
        panel.setDocument(doc.get());
        auto button = [&](const char* name) { return panel.findChild<QPushButton*>(QLatin1String(name)); };
        QVERIFY(!button("tileAdd")->isEnabled());
        QVERIFY(!button("tileDelete")->isEnabled());
        QVERIFY(!button("terrainAdd")->isEnabled());
        QVERIFY(button("tileImport")->isEnabled()); // importar pergunta o tamanho da peça
        panel.setDocument(nullptr);
        QVERIFY(!button("tileImport")->isEnabled());
        auto map = mapDoc();
        panel.setDocument(map.get());
        panel.setCurrentLayer(1);
        QVERIFY(button("tileAdd")->isEnabled());
        QVERIFY(button("terrainAdd")->isEnabled());
    }

    void newLayerDialogChoosesSize()
    {
        NewTilemapLayerDialog d;
        auto* combo = d.findChild<QComboBox*>(QStringLiteral("tileSizeCombo"));
        QVERIFY(combo);
        QCOMPARE(combo->count(), 6);
        QCOMPARE(d.tileSize(), QSize(16, 16));
        combo->setCurrentIndex(combo->findText(QStringLiteral("32×32")));
        QCOMPARE(d.tileSize(), QSize(32, 32));
        d.lockTileSize(QSize(24, 12)); // tamanho de um tileset que já tem peças, mesmo fora da lista
        QVERIFY(!combo->isEnabled());
        QCOMPARE(d.tileSize(), QSize(24, 12));
    }

    void terrainDialogDefaults()
    {
        NewTerrainDialog d(3);
        auto* name = d.findChild<QLineEdit*>(QStringLiteral("terrainName"));
        QVERIFY(name);
        QCOMPARE(d.name(), QStringLiteral("Terreno 3"));
        QVERIFY(d.findChild<QPushButton*>(QStringLiteral("terrainColor")));
        QCOMPARE(qAlpha(d.color()), 255);
        name->setText(QStringLiteral("  Água "));
        QCOMPARE(d.name(), QStringLiteral("Água"));
    }
    void animateButtonsFollowChoice()
    {
        auto doc = std::make_unique<Document>(Sprite::create(16, 8));
        addTilemapLayer(*doc, 0, QSize(8, 8));
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        auto button = [&](const char* name) { return panel.findChild<QPushButton*>(QLatin1String(name)); };
        QVERIFY(button("tileAnimate") && button("tileStop") && button("terrainAnimate"));
        QCOMPARE(button("tileAnimate")->text(), QStringLiteral("Animar…"));
        QCOMPARE(button("tileStop")->text(), QStringLiteral("Parar"));
        QCOMPARE(button("terrainAnimate")->text(), QStringLiteral("Animar terreno…"));
        QVERIFY(!button("tileAnimate")->isEnabled()); // sem peça
        QVERIFY(!button("tileStop")->isEnabled());
        QVERIFY(!button("terrainAnimate")->isEnabled()); // sem terreno
        addTile(*doc, solid(qRgb(255, 0, 0)));
        QCOMPARE(panel.currentTile(), 0);
        QVERIFY(button("tileAnimate")->isEnabled());
        QVERIFY(!button("tileStop")->isEnabled()); // peça parada
        QVERIFY(setTileFrameCount(*doc, 0, 3));
        QVERIFY(button("tileStop")->isEnabled());
        addTerrain(*doc, 1, QStringLiteral("Grama"), qRgb(0, 200, 0));
        QVERIFY(button("terrainAnimate")->isEnabled());
    }

    void stopReturnsToOneFrame()
    {
        auto doc = mapDoc();
        QVERIFY(setTileFrameCount(*doc, 0, 3));
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        panel.findChild<QListWidget*>(QStringLiteral("tileList"))->setCurrentRow(0);
        panel.findChild<QPushButton*>(QStringLiteral("tileStop"))->click();
        QCOMPARE(tileFrameCount(doc->sprite().tileset(), 0), 1);
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Parar animação"));
    }

    void iconFollowsTimelineFrame()
    {
        auto doc = mapDoc();
        QVERIFY(setTileFrameCount(*doc, 0, 2));
        StrokeSession fill(*doc, 1, 1, qRgb(0, 0, 255), StrokeSession::Mode::Paint);
        for (int y = 0; y < 8; ++y)
            fill.addPoint(QPoint(y % 2 ? 7 : 0, y)), fill.addPoint(QPoint(y % 2 ? 0 : 7, y));
        fill.finish(); // o quadro 1 da peça 0 fica azul
        TilesetPanel panel;
        panel.setDocument(doc.get());
        auto* list = panel.findChild<QListWidget*>(QStringLiteral("tileList"));
        QCOMPARE(iconCenter(list, 0), qRgb(255, 0, 0));
        QCOMPARE(list->item(0)->toolTip(), QStringLiteral("Peça 0 — 2 quadros"));
        QCOMPARE(list->item(1)->toolTip(), QStringLiteral("Peça 1"));
        panel.setCurrentFrame(1);
        QCOMPARE(iconCenter(list, 0), qRgb(0, 0, 255));
        QCOMPARE(iconCenter(list, 1), qRgb(0, 0, 255)); // peça parada: igual em todo quadro
        panel.setCurrentFrame(2);
        QCOMPARE(iconCenter(list, 0), qRgb(255, 0, 0));
    }

    void animateSignals()
    {
        auto doc = mapDoc();
        addTerrain(*doc, 1, QStringLiteral("Grama"), qRgb(0, 200, 0));
        TilesetPanel panel;
        panel.setDocument(doc.get());
        panel.setCurrentLayer(1);
        panel.findChild<QListWidget*>(QStringLiteral("tileList"))->setCurrentRow(1);
        QSignalSpy tile(&panel, &TilesetPanel::animateTileRequested);
        QSignalSpy terrain(&panel, &TilesetPanel::animateTerrainRequested);
        panel.findChild<QPushButton*>(QStringLiteral("tileAnimate"))->click();
        panel.findChild<QPushButton*>(QStringLiteral("terrainAnimate"))->click();
        QCOMPARE(tile.count(), 1);
        QCOMPARE(tile.first().at(0).toInt(), 1);
        QCOMPARE(terrain.count(), 1);
        QCOMPARE(terrain.first().at(0).toInt(), 0);
    }

    void tileAnimationDialogDefaults()
    {
        TileAnimationDialog fresh(1, QStringLiteral("Animar peça"));
        auto* spin = fresh.findChild<QSpinBox*>(QStringLiteral("tileFramesSpin"));
        QVERIFY(spin);
        QCOMPARE(spin->minimum(), 2);
        QCOMPARE(spin->maximum(), 16);
        QCOMPARE(fresh.frameCount(), 4);
        QCOMPARE(fresh.windowTitle(), QStringLiteral("Animar peça"));
        TileAnimationDialog again(6, QStringLiteral("Animar terreno"));
        QCOMPARE(again.frameCount(), 6);
    }
};

QTEST_MAIN(TstTilesetPanel)
#include "tst_tilesetpanel.moc"
