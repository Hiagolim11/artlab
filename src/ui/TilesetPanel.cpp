#include "TilesetPanel.h"

#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

#include "Document.h"
#include "Sprite.h"
#include "TilemapOps.h"

namespace {

constexpr int kIconSide = 32;

// Miniatura da peça; com mais de um quadro, a contagem no canto de baixo à direita.
QIcon tileIcon(const QImage& tile, int frames)
{
    QPixmap pm(kIconSide, kIconSide);
    pm.fill(QColor(70, 70, 70));
    QPainter p(&pm);
    // Xadrez por baixo, para ver as partes transparentes da peça.
    const int cell = kIconSide / 4;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x)
            if ((x + y) % 2)
                p.fillRect(x * cell, y * cell, cell, cell, QColor(100, 100, 100));
    if (!tile.isNull()) {
        const QSize fitted = tile.size().scaled(kIconSide, kIconSide, Qt::KeepAspectRatio);
        const QRect target(QPoint((kIconSide - fitted.width()) / 2, (kIconSide - fitted.height()) / 2), fitted);
        p.drawImage(target, tile); // sem suavização: pixel art
    }
    if (frames > 1) {
        QFont font = p.font();
        font.setPixelSize(9);
        font.setBold(true);
        p.setFont(font);
        const QRect badge(kIconSide - 13, kIconSide - 11, 13, 11);
        p.fillRect(badge, QColor(20, 16, 14, 220));
        p.setPen(QColor(240, 220, 170));
        p.drawText(badge, Qt::AlignCenter, QString::number(frames));
    }
    return QIcon(pm);
}

QIcon colorIcon(QRgb color)
{
    QPixmap pm(12, 12);
    pm.fill(QColor::fromRgb(color));
    return QIcon(pm);
}

} // namespace

TilesetPanel::TilesetPanel(QWidget* parent)
    : QWidget(parent)
{
    tiles_ = new QListWidget(this);
    tiles_->setObjectName(QStringLiteral("tileList"));
    tiles_->setViewMode(QListView::IconMode);
    tiles_->setIconSize(QSize(kIconSide, kIconSide));
    tiles_->setGridSize(QSize(kIconSide + 6, kIconSide + 6));
    tiles_->setMovement(QListView::Static);
    tiles_->setResizeMode(QListView::Adjust);
    tiles_->setUniformItemSizes(true);
    tiles_->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(tiles_, &QListWidget::currentRowChanged, this, &TilesetPanel::chooseTile);

    auto makeButton = [this](const char* name, const QString& text, const QString& tip) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(QLatin1String(name));
        b->setToolTip(tip);
        return b;
    };
    add_ = makeButton("tileAdd", tr("Nova"), tr("Nova peça vazia"));
    fromSelection_ = makeButton("tileFromSelection", tr("Da seleção"), tr("Nova peça com os pixels da seleção"));
    delete_ = makeButton("tileDelete", tr("Apagar"), tr("Apagar a peça escolhida (as células com ela ficam vazias)"));
    import_ = makeButton("tileImport", tr("Importar…"), tr("Importar peças de uma imagem PNG"));
    connect(add_, &QPushButton::clicked, this, [this] {
        const int tile = doc_ ? addTile(*doc_) : -1;
        if (tile >= 0)
            tiles_->setCurrentRow(tile);
    });
    connect(delete_, &QPushButton::clicked, this, [this] {
        if (doc_)
            deleteTile(*doc_, currentTile_);
    });
    connect(fromSelection_, &QPushButton::clicked, this, &TilesetPanel::tileFromSelectionRequested);
    connect(import_, &QPushButton::clicked, this, &TilesetPanel::importRequested);
    animate_ = makeButton("tileAnimate", tr("Animar…"),
                          tr("Quadros da peça: no quadro f da linha do tempo ela mostra o quadro f mod N"));
    stop_ = makeButton("tileStop", tr("Parar"), tr("A peça volta a ter um quadro só (fica o primeiro)"));
    connect(animate_, &QPushButton::clicked, this, [this] {
        if (currentTile_ >= 0)
            emit animateTileRequested(currentTile_);
    });
    connect(stop_, &QPushButton::clicked, this, [this] {
        if (doc_)
            setTileFrameCount(*doc_, currentTile_, 1);
    });

    terrains_ = new QListWidget(this);
    terrains_->setObjectName(QStringLiteral("terrainList"));
    terrains_->setMaximumHeight(90);
    connect(terrains_, &QListWidget::currentRowChanged, this, &TilesetPanel::chooseTerrain);
    addTerrain_ = makeButton("terrainAdd", tr("Novo terreno…"), tr("Terreno com autotile: 15 peças e o molde 4×4"));
    connect(addTerrain_, &QPushButton::clicked, this, &TilesetPanel::terrainRequested);
    animateTerrain_ = makeButton("terrainAnimate", tr("Animar terreno…"),
                                 tr("Os mesmos quadros em todas as peças do terreno escolhido"));
    connect(animateTerrain_, &QPushButton::clicked, this, [this] {
        if (currentTerrain_ >= 0)
            emit animateTerrainRequested(currentTerrain_);
    });

    auto* buttons = new QGridLayout;
    buttons->addWidget(add_, 0, 0);
    buttons->addWidget(fromSelection_, 0, 1);
    buttons->addWidget(delete_, 1, 0);
    buttons->addWidget(import_, 1, 1);
    buttons->addWidget(animate_, 2, 0);
    buttons->addWidget(stop_, 2, 1);
    auto* terrainButtons = new QGridLayout;
    terrainButtons->addWidget(addTerrain_, 0, 0);
    terrainButtons->addWidget(animateTerrain_, 0, 1);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addWidget(tiles_, 1);
    layout->addLayout(buttons);
    layout->addWidget(new QLabel(tr("Terrenos"), this));
    layout->addWidget(terrains_);
    layout->addLayout(terrainButtons);
    refresh();
}

void TilesetPanel::setDocument(Document* doc)
{
    if (doc_)
        disconnect(doc_, nullptr, this, nullptr);
    doc_ = doc;
    layer_ = -1;
    currentTile_ = -1;
    currentTerrain_ = -1;
    if (doc_) {
        connect(doc_, &Document::layersChanged, this, &TilesetPanel::refresh);
        connect(doc_, &Document::selectionChanged, this, &TilesetPanel::updateButtons);
        connect(doc_, &Document::pixelsChanged, this, [this](int layer) {
            if (layer >= 0 && layer < doc_->sprite().layerCount() && doc_->sprite().layer(layer).isTilemap())
                scheduleIcons();
        });
        connect(doc_, &QObject::destroyed, this, [this] { setDocument(nullptr); });
    }
    refresh();
}

void TilesetPanel::setCurrentLayer(int layer)
{
    layer_ = layer;
    updateButtons();
}

void TilesetPanel::setCurrentFrame(int frame)
{
    frame_ = std::max(0, frame);
    refreshIcons();
}

void TilesetPanel::refresh()
{
    const QSignalBlocker blockTiles(tiles_);
    const QSignalBlocker blockTerrains(terrains_);
    tiles_->clear();
    terrains_->clear();
    iconKeys_.clear();
    if (doc_) {
        const Tileset& ts = doc_->sprite().tileset();
        for (int i = 0; i < int(ts.tiles.size()); ++i) {
            const int frames = tileFrameCount(ts, i);
            const QImage& shown = tileFrameImage(ts, i, frame_);
            auto* item = new QListWidgetItem(tileIcon(shown, frames), QString(), tiles_);
            item->setToolTip(frames > 1 ? tr("Peça %1 — %2 quadros").arg(i).arg(frames) : tr("Peça %1").arg(i));
            iconKeys_.push_back(shown.cacheKey());
        }
        for (const TerrainInfo& t : ts.terrains)
            new QListWidgetItem(colorIcon(t.color), t.name, terrains_);
    }
    // Mantém a escolha (presa ao fim da lista); sem escolha, fica com a primeira.
    const int tile = tiles_->count() == 0 ? -1 : std::clamp(currentTile_, 0, tiles_->count() - 1);
    const int terrain = terrains_->count() == 0 ? -1 : std::clamp(currentTerrain_, 0, terrains_->count() - 1);
    tiles_->setCurrentRow(tile);
    terrains_->setCurrentRow(terrain);
    if (tile != currentTile_)
        chooseTile(tile);
    if (terrain != currentTerrain_)
        chooseTerrain(terrain);
    updateButtons();
}

void TilesetPanel::scheduleIcons()
{
    if (iconsPending_)
        return;
    iconsPending_ = true;
    QTimer::singleShot(0, this, &TilesetPanel::refreshIcons); // um traço avisa muitas vezes: junta tudo
}

void TilesetPanel::refreshIcons()
{
    iconsPending_ = false;
    if (!doc_)
        return;
    const Tileset& ts = doc_->sprite().tileset();
    if (ts.tiles.size() != iconKeys_.size() || int(ts.tiles.size()) != tiles_->count()) {
        refresh();
        return;
    }
    for (int i = 0; i < int(ts.tiles.size()); ++i) {
        const QImage& shown = tileFrameImage(ts, i, frame_);
        if (shown.cacheKey() == iconKeys_[size_t(i)])
            continue;
        tiles_->item(i)->setIcon(tileIcon(shown, tileFrameCount(ts, i)));
        iconKeys_[size_t(i)] = shown.cacheKey();
    }
}

void TilesetPanel::updateButtons()
{
    const bool sized = doc_ && doc_->sprite().tileset().hasTileSize();
    add_->setEnabled(sized);
    fromSelection_->setEnabled(sized && !doc_->selection().isEmpty());
    delete_->setEnabled(sized && currentTile_ >= 0);
    import_->setEnabled(doc_ != nullptr);
    addTerrain_->setEnabled(sized);
    animate_->setEnabled(sized && currentTile_ >= 0);
    stop_->setEnabled(sized && currentTile_ >= 0 && tileFrameCount(doc_->sprite().tileset(), currentTile_) > 1);
    animateTerrain_->setEnabled(sized && currentTerrain_ >= 0);
}

void TilesetPanel::chooseTile(int tile)
{
    currentTile_ = tile;
    updateButtons();
    emit tileChosen(tile);
}

void TilesetPanel::chooseTerrain(int terrain)
{
    currentTerrain_ = terrain;
    updateButtons();
    emit terrainChosen(terrain);
}
