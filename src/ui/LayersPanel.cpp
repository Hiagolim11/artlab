#include "LayersPanel.h"

#include "Document.h"
#include "LayerOps.h"
#include "Sprite.h"
#include "TouchLayout.h"
#include "UiMode.h"

#include <QComboBox>
#include <QEvent>
#include <QGridLayout>
#include <QMouseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// Cadeado 12×12 em pixels, para a linha da camada travada.
QIcon lockIcon()
{
    static const QIcon icon = [] {
        QPixmap pm(12, 12);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        const QColor metal(0xd9, 0xa4, 0x41);
        const QColor dark(0x3b, 0x1e, 0x12);
        // Arco.
        p.fillRect(4, 1, 4, 1, metal);
        p.fillRect(3, 2, 1, 3, metal);
        p.fillRect(8, 2, 1, 3, metal);
        // Corpo com o buraco da chave.
        p.fillRect(2, 5, 8, 6, metal);
        p.fillRect(2, 10, 8, 1, dark);
        p.fillRect(5, 7, 2, 2, dark);
        return QIcon(pm);
    }();
    return icon;
}

constexpr int kKindRole = Qt::UserRole + 1;      // RowKind
constexpr int kCollapsedRole = Qt::UserRole + 2; // linha de grupo recolhida
constexpr int kTilemapRole = Qt::UserRole + 3;   // camada de tilemap: o nome aparece com "▦ " na frente
constexpr int kIndent = 14;                      // recuo das camadas do grupo; seta da linha do grupo
enum RowKind { LooseRow = 0, MemberRow = 1, GroupRow = 2 };

// Recua as camadas de grupo e desenha a seta da linha do grupo; no modo toque, cada linha tem pelo menos a
// altura de um dedo.
class LayerRowDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        if (touchUi())
            s.setHeight(std::max(s.height(), kTouchTarget));
        return s;
    }

    // A marca de tilemap entra só no texto desenhado: o texto do item continua sendo o nome (renomear não a leva).
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (index.data(kTilemapRole).toBool())
            option->text = QStringLiteral("▦ ") + option->text;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const int kind = index.data(kKindRole).toInt();
        if (kind == LooseRow) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        QStyleOptionViewItem shifted = option;
        shifted.rect.setLeft(option.rect.left() + kIndent);
        if (option.state & QStyle::State_Selected)
            painter->fillRect(QRect(option.rect.left(), option.rect.top(), kIndent, option.rect.height()),
                              option.palette.brush(QPalette::Highlight));
        QStyledItemDelegate::paint(painter, shifted, index);
        if (kind == GroupRow) {
            // Seta: ▸ recolhido, ▾ aberto.
            const bool collapsed = index.data(kCollapsedRole).toBool();
            const QPointF c(option.rect.left() + kIndent / 2.0, option.rect.center().y() + 0.5);
            QPolygonF arrow;
            if (collapsed)
                arrow << c + QPointF(-2, -4) << c + QPointF(3, 0) << c + QPointF(-2, 4);
            else
                arrow << c + QPointF(-4, -2) << c + QPointF(4, -2) << c + QPointF(0, 3);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(Qt::NoPen);
            painter->setBrush(option.palette.color(option.state & QStyle::State_Selected ? QPalette::HighlightedText
                                                                                         : QPalette::Text));
            painter->drawPolygon(arrow);
            painter->restore();
        }
    }

    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option,
                     const QModelIndex& index) override
    {
        QStyleOptionViewItem shifted = option;
        if (index.data(kKindRole).toInt() != LooseRow)
            shifted.rect.setLeft(option.rect.left() + kIndent);
        return QStyledItemDelegate::editorEvent(event, model, shifted, index);
    }

    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option,
                              const QModelIndex& index) const override
    {
        QStyleOptionViewItem shifted = option;
        if (index.data(kKindRole).toInt() != LooseRow)
            shifted.rect.setLeft(option.rect.left() + kIndent);
        QStyledItemDelegate::updateEditorGeometry(editor, shifted, index);
    }
};

} // namespace

LayersPanel::LayersPanel(QWidget* parent)
    : QWidget(parent)
{
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("layerList"));
    list_->setDragDropMode(QAbstractItemView::InternalMove);
    list_->setDefaultDropAction(Qt::MoveAction);
    list_->setSelectionMode(QAbstractItemView::SingleSelection);
    list_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    list_->setIconSize(QSize(12, 12));
    list_->setItemDelegate(new LayerRowDelegate(list_));
    list_->viewport()->installEventFilter(this);
    connect(list_, &QListWidget::itemChanged, this, &LayersPanel::onItemChanged);
    connect(list_, &QListWidget::currentRowChanged, this, &LayersPanel::onCurrentRowChanged);
    connect(list_->model(), &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex&, int start, int, const QModelIndex&, int destination) {
                onRowsMoved(start, destination);
            });

    lockButton_ = new QPushButton(tr("Travar"), this);
    lockButton_->setObjectName(QStringLiteral("lockButton"));
    lockButton_->setCheckable(true);
    lockButton_->setToolTip(tr("Travar a camada atual"));
    connect(lockButton_, &QPushButton::toggled, this, [this](bool on) {
        if (doc_ && !syncing_)
            setLayerLocked(*doc_, current_, on);
    });

    opacitySlider_ = new QSlider(Qt::Horizontal, this);
    opacitySlider_->setObjectName(QStringLiteral("opacitySlider"));
    opacitySlider_->setRange(0, 100);
    opacitySlider_->setValue(100);
    opacitySlider_->setToolTip(tr("Opacidade"));
    opacityValue_ = new QLabel(QStringLiteral("100%"), this);
    opacityValue_->setMinimumWidth(opacityValue_->fontMetrics().horizontalAdvance(QStringLiteral("100%")));
    connect(opacitySlider_, &QSlider::valueChanged, this, [this](int v) {
        opacityValue_->setText(QStringLiteral("%1%").arg(v));
        if (doc_ && !syncing_)
            setLayerOpacity(*doc_, current_, v);
    });

    blendCombo_ = new QComboBox(this);
    blendCombo_->setObjectName(QStringLiteral("blendCombo"));
    blendCombo_->setToolTip(tr("Modo de mistura: como a camada se junta com as de baixo"));
    for (int i = 0; i < kBlendModeCount; ++i)
        blendCombo_->addItem(blendName(BlendMode(i)));
    connect(blendCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (doc_ && !syncing_ && index >= 0)
            setLayerBlend(*doc_, current_, BlendMode(index));
    });

    auto makeButton = [this](const QString& text, const char* name, const QString& tip) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(QLatin1String(name));
        b->setToolTip(tip);
        return b;
    };
    addButton_ = makeButton(tr("Nova"), "addLayerButton", tr("Nova camada"));
    duplicateButton_ = makeButton(tr("Duplicar"), "duplicateLayerButton", tr("Duplicar camada"));
    deleteButton_ = makeButton(tr("Apagar"), "deleteLayerButton", tr("Apagar camada"));
    upButton_ = makeButton(tr("Subir"), "moveLayerUpButton", tr("Subir camada"));
    downButton_ = makeButton(tr("Descer"), "moveLayerDownButton", tr("Descer camada"));
    mergeButton_ = makeButton(tr("Mesclar abaixo"), "mergeDownButton", tr("Mesclar com a de baixo"));
    groupButton_ = makeButton(tr("Agrupar"), "groupButton",
                              tr("Põe a camada atual num grupo novo; Subir/Descer na borda do grupo entra ou sai dele"));
    connect(groupButton_, &QPushButton::clicked, this, [this] {
        const int index = addGroup(*doc_, current_);
        if (index >= 0)
            setCurrentLayer(index);
    });

    connect(addButton_, &QPushButton::clicked, this, [this] {
        const int index = addLayer(*doc_, current_);
        if (index >= 0)
            setCurrentLayer(index);
    });
    connect(duplicateButton_, &QPushButton::clicked, this, [this] {
        const int index = duplicateLayer(*doc_, current_);
        if (index >= 0)
            setCurrentLayer(index);
    });
    connect(deleteButton_, &QPushButton::clicked, this, [this] { deleteLayer(*doc_, current_); });
    connect(upButton_, &QPushButton::clicked, this, [this] {
        const int index = moveLayerStep(*doc_, current_, +1);
        if (index >= 0)
            setCurrentLayer(index);
    });
    connect(downButton_, &QPushButton::clicked, this, [this] {
        const int index = moveLayerStep(*doc_, current_, -1);
        if (index >= 0)
            setCurrentLayer(index);
    });
    connect(mergeButton_, &QPushButton::clicked, this, [this] {
        const int below = current_ - 1;
        if (mergeLayerDown(*doc_, current_))
            setCurrentLayer(below);
    });

    auto* opacity = new QHBoxLayout;
    opacity->addWidget(new QLabel(tr("Opacidade"), this));
    opacity->addWidget(opacitySlider_, 1);
    opacity->addWidget(opacityValue_);
    opacity->addWidget(lockButton_);

    auto* buttons = new QGridLayout;
    buttons->addWidget(addButton_, 0, 0);
    buttons->addWidget(duplicateButton_, 0, 1);
    buttons->addWidget(deleteButton_, 0, 2);
    buttons->addWidget(upButton_, 1, 0);
    buttons->addWidget(downButton_, 1, 1);
    buttons->addWidget(mergeButton_, 1, 2);
    buttons->addWidget(groupButton_, 2, 0);
    buttons->addWidget(blendCombo_, 2, 1, 1, 2);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addWidget(list_, 1);
    layout->addLayout(opacity);
    layout->addLayout(buttons);

    if (touchUi())
        enlargeForTouch(this);
    rebuild();
}

void LayersPanel::setDocument(Document* doc)
{
    if (doc_)
        disconnect(doc_, nullptr, this, nullptr);
    doc_ = doc;
    const bool changed = current_ != 0;
    current_ = 0;
    if (doc_)
        connect(doc_, &Document::layersChanged, this, &LayersPanel::onLayersChanged);
    rebuild();
    if (changed)
        emit currentLayerChanged(current_);
}

int LayersPanel::layerCount() const
{
    return doc_ ? doc_->sprite().layerCount() : 0;
}

void LayersPanel::setCurrentLayer(int layer)
{
    if (!doc_)
        return;
    layer = std::clamp(layer, 0, layerCount() - 1);
    const bool changed = layer != current_;
    current_ = layer;
    {
        const bool was = syncing_;
        syncing_ = true;
        list_->setCurrentRow(rowForLayer(current_));
        syncing_ = was;
    }
    updateControls();
    if (changed)
        emit currentLayerChanged(current_);
}

void LayersPanel::rebuild()
{
    const bool was = syncing_;
    syncing_ = true;
    list_->clear();
    const int n = layerCount();
    for (int row = 0; row < n; ++row) {
        const int layer = layerForRow(row);
        const LayerInfo& info = doc_->sprite().layer(layer);
        auto* item = new QListWidgetItem(info.name);
        item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable | Qt::ItemIsUserCheckable
                       | Qt::ItemIsDragEnabled);
        item->setCheckState(info.visible ? Qt::Checked : Qt::Unchecked);
        item->setToolTip(tr("Marque para mostrar a camada; duplo clique renomeia"));
        if (info.isReference()) {
            QFont font = item->font();
            font.setItalic(true);
            item->setFont(font);
            item->setToolTip(tr("Camada de referência: aparece só no editor; não é exportada"));
        }
        if (info.isTilemap()) {
            item->setData(kTilemapRole, true);
            item->setToolTip(tr("Camada de tilemap: pinte com o Pincel de peça e o Pincel de terreno; duplo clique "
                                "renomeia"));
        }
        if (info.locked)
            item->setIcon(lockIcon());
        const Sprite& s = doc_->sprite();
        if (s.isGroup(layer)) {
            QFont font = item->font();
            font.setBold(true);
            item->setFont(font);
            item->setData(kKindRole, GroupRow);
            item->setToolTip(tr("Grupo: marque para mostrar; a seta recolhe; duplo clique renomeia"));
        } else {
            item->setData(kKindRole, s.groupOf(layer) >= 0 ? MemberRow : LooseRow);
        }
        list_->addItem(item);
    }
    applyCollapsed();
    if (n > 0)
        list_->setCurrentRow(rowForLayer(current_));
    syncing_ = was;
    updateControls();
}

void LayersPanel::applyCollapsed()
{
    if (!doc_)
        return;
    const Sprite& s = doc_->sprite();
    QSet<int> present;
    for (int layer = 0; layer < s.layerCount(); ++layer) {
        QListWidgetItem* item = list_->item(rowForLayer(layer));
        if (!item)
            continue;
        if (s.isGroup(layer)) {
            present.insert(s.layer(layer).groupId);
            item->setData(kCollapsedRole, collapsed_.contains(s.layer(layer).groupId));
            list_->setRowHidden(rowForLayer(layer), false);
        } else {
            const int g = s.groupOf(layer);
            list_->setRowHidden(rowForLayer(layer), g >= 0 && collapsed_.contains(s.layer(g).groupId));
        }
    }
    collapsed_.intersect(present); // grupos que sumiram
}

bool LayersPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == list_->viewport() && doc_
        && (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick)) {
        const QPoint pos = static_cast<QMouseEvent*>(event)->position().toPoint();
        const QModelIndex index = list_->indexAt(pos);
        if (index.isValid() && index.data(kKindRole).toInt() == GroupRow
            && pos.x() < list_->visualRect(index).left() + kIndent) {
            if (event->type() == QEvent::MouseButtonPress) {
                const int id = doc_->sprite().layer(layerForRow(index.row())).groupId;
                if (collapsed_.contains(id))
                    collapsed_.remove(id);
                else
                    collapsed_.insert(id);
                const bool was = syncing_;
                syncing_ = true;
                applyCollapsed();
                syncing_ = was;
                list_->viewport()->update();
            }
            return true; // a seta não seleciona nem começa a arrastar
        }
    }
    return QWidget::eventFilter(watched, event);
}

void LayersPanel::updateControls()
{
    const int n = layerCount();
    const bool has = doc_ && n > 0;
    addButton_->setEnabled(has);
    duplicateButton_->setEnabled(has);
    deleteButton_->setEnabled(has && n > 1);
    bool canUp = false;
    bool canDown = false;
    bool canMerge = false;
    bool canGroup = false;
    if (has) {
        const Sprite& s = doc_->sprite();
        if (s.isGroup(current_)) {
            canUp = current_ < n - 1;
            canDown = s.groupBottom(current_) > 0;
        } else if (s.groupOf(current_) >= 0) {
            canUp = canDown = true; // na borda, entra/sai do grupo
        } else {
            canUp = current_ < n - 1;
            canDown = current_ > 0;
            canGroup = true;
        }
        canMerge = current_ > 0 && !s.layer(current_).isReference() && !s.layer(current_ - 1).isReference()
                   && !s.isGroup(current_) && !s.isGroup(current_ - 1)
                   && s.layer(current_).groupId == s.layer(current_ - 1).groupId;
    }
    upButton_->setEnabled(canUp);
    downButton_->setEnabled(canDown);
    mergeButton_->setEnabled(canMerge);
    groupButton_->setEnabled(canGroup && n < Sprite::kMaxLayers);
    lockButton_->setEnabled(has);
    opacitySlider_->setEnabled(has);
    blendCombo_->setEnabled(has);

    const bool was = syncing_;
    syncing_ = true;
    if (has) {
        const LayerInfo& info = doc_->sprite().layer(current_);
        lockButton_->setChecked(info.locked);
        opacitySlider_->setValue(info.opacityPercent);
        blendCombo_->setCurrentIndex(int(info.blend));
    } else {
        lockButton_->setChecked(false);
        opacitySlider_->setValue(100);
        blendCombo_->setCurrentIndex(0);
    }
    syncing_ = was;
}

void LayersPanel::onLayersChanged()
{
    const int clamped = std::clamp(current_, 0, std::max(layerCount() - 1, 0));
    const bool changed = clamped != current_;
    current_ = clamped;
    if (syncing_) {
        // A mudança veio da própria lista (arrasto, caixa ou nome): a linha já mostra o novo
        // estado, e refazer agora apagaria o item que está emitindo o sinal. Refaz depois.
        if (!rebuildPending_) {
            rebuildPending_ = true;
            QTimer::singleShot(0, this, [this] {
                rebuildPending_ = false;
                rebuild();
            });
        }
        updateControls();
    } else {
        rebuild();
    }
    if (changed)
        emit currentLayerChanged(current_);
}

void LayersPanel::onItemChanged(QListWidgetItem* item)
{
    if (syncing_ || !doc_)
        return;
    const int layer = layerForRow(list_->row(item));
    if (layer < 0 || layer >= layerCount())
        return;
    // Cópias: as operações refazem a lista de camadas do sprite.
    const bool wasVisible = doc_->sprite().layer(layer).visible;
    const QString oldName = doc_->sprite().layer(layer).name;
    const bool visible = item->checkState() == Qt::Checked;
    syncing_ = true;
    const bool visibilityChanged = visible != wasVisible && setLayerVisible(*doc_, layer, visible);
    const bool renamed = !visibilityChanged && item->text() != oldName && renameLayer(*doc_, layer, item->text());
    syncing_ = false;
    if (!visibilityChanged && !renamed && item->text() != doc_->sprite().layer(layer).name) {
        // Nome recusado (vazio): volta o texto.
        const bool was = syncing_;
        syncing_ = true;
        item->setText(doc_->sprite().layer(layer).name);
        syncing_ = was;
    }
}

void LayersPanel::onCurrentRowChanged(int row)
{
    if (syncing_ || !doc_ || row < 0)
        return;
    const int layer = layerForRow(row);
    if (layer == current_)
        return;
    current_ = layer;
    updateControls();
    emit currentLayerChanged(current_);
}

void LayersPanel::onRowsMoved(int start, int destination)
{
    if (syncing_ || !doc_)
        return;
    // A linha `start` foi parar antes da antiga `destination`.
    const int newRow = destination > start ? destination - 1 : destination;
    const int from = layerForRow(start);
    const int to = layerForRow(newRow);
    syncing_ = true;
    const int moved = moveLayerTo(*doc_, from, to);
    syncing_ = false;
    if (moved < 0) {
        rebuild();
        return;
    }
    setCurrentLayer(moved);
}
