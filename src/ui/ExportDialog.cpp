#include "ExportDialog.h"

#include "DialogPresentation.h"
#include "GodotExport.h"
#include "Sprite.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString extensionFor(ExportKind kind)
{
    switch (kind) {
    case ExportKind::Gif:
        return QStringLiteral("gif");
    case ExportKind::GodotTilemap:
        return QStringLiteral("tscn");
    default:
        return QStringLiteral("png");
    }
}

// O tipo Godot só serve com uma camada de tilemap e alguma peça (exportGodotTilemap recusa o resto).
bool canExportGodot(const Sprite& sprite)
{
    return hasTilemapLayer(sprite) && !sprite.tileset().tiles.empty();
}

// Troca .png/.gif/.tscn pela extensão dada; sem extensão, acrescenta. Outras extensões ficam no nome.
QString withExtension(const QString& path, const QString& ext)
{
    if (path.trimmed().isEmpty())
        return path;
    const int slash = std::max(path.lastIndexOf(QLatin1Char('/')), path.lastIndexOf(QLatin1Char('\\')));
    const int dot = path.lastIndexOf(QLatin1Char('.'));
    QString base = path;
    if (dot > slash + 1) {
        const QString suffix = path.mid(dot + 1).toLower();
        if (suffix == QLatin1String("png") || suffix == QLatin1String("gif") || suffix == QLatin1String("tscn"))
            base = path.left(dot);
    }
    return base + QLatin1Char('.') + ext;
}

} // namespace

ExportDialog::ExportDialog(const Sprite& sprite, const ExportRequest& initial, QWidget* parent)
    : QDialog(parent)
    , sprite_(sprite)
{
    setWindowTitle(tr("Exportar"));
    askPath = [this](const QString& suggested, ExportKind kind) {
        const QString filter = kind == ExportKind::Gif            ? tr("GIF animado (*.gif)")
                               : kind == ExportKind::GodotTilemap ? tr("Cena do Godot (*.tscn)")
                                                                  : tr("Imagens PNG (*.png)");
        return QFileDialog::getSaveFileName(this, tr("Exportar"), suggested, filter);
    };

    kind_ = new QComboBox(this);
    kind_->setObjectName(QStringLiteral("kindCombo"));
    kind_->addItems({tr("Spritesheet PNG"), tr("GIF animado"), tr("PNGs soltos"), tr("Godot 4 (tilemap)")});
    kind_->setItemData(int(ExportKind::GodotTilemap),
                       tr("A folha de peças, o TileSet (.tres) com os terrenos e uma cena (.tscn) com o mapa"),
                       Qt::ToolTipRole);
    if (!canExportGodot(sprite)) {
        QStandardItem* godot = qobject_cast<QStandardItemModel*>(kind_->model())->item(int(ExportKind::GodotTilemap));
        godot->setEnabled(false);
        godot->setToolTip(tr("Precisa de uma camada de tilemap com peças"));
    }

    path_ = new QLineEdit(this);
    path_->setObjectName(QStringLiteral("pathEdit"));
    path_->setMinimumWidth(280);
    auto* browseButton = new QPushButton(tr("Escolher…"), this);
    browseButton->setObjectName(QStringLiteral("browseButton"));
    browseButton->setAutoDefault(false);
    auto* pathRow = new QHBoxLayout;
    pathRow->addWidget(path_, 1);
    pathRow->addWidget(browseButton);

    scale_ = new QSpinBox(this);
    scale_->setObjectName(QStringLiteral("scaleSpin"));
    scale_->setRange(kMinExportScale, kMaxExportScale);
    scale_->setSuffix(tr("×"));

    visibleOnly_ = new QCheckBox(tr("Só camadas visíveis"), this);
    visibleOnly_->setObjectName(QStringLiteral("visibleOnlyCheck"));

    const int frames = sprite.frameCount();
    const auto& tags = sprite.tags();
    frames_ = new QComboBox(this);
    frames_->setObjectName(QStringLiteral("framesCombo"));
    frames_->addItem(tr("Intervalo"));
    for (const FrameTag& t : tags)
        frames_->addItem(tr("Tag: %1 (%2–%3)").arg(t.name).arg(t.from + 1).arg(t.to + 1));
    if (!tags.empty())
        frames_->addItem(tr("Cada tag num arquivo"));
    frames_->setEnabled(!tags.empty());
    frames_->setToolTip(tr("Exporta o intervalo escolhido, só uma tag (no GIF, no sentido dela) ou cada tag num "
                           "arquivo com o nome da tag"));
    from_ = new QSpinBox(this);
    from_->setObjectName(QStringLiteral("fromSpin"));
    from_->setRange(1, frames);
    to_ = new QSpinBox(this);
    to_->setObjectName(QStringLiteral("toSpin"));
    to_->setRange(1, frames);
    auto* rangeRow = new QHBoxLayout;
    rangeRow->addWidget(from_);
    rangeRow->addWidget(new QLabel(tr("até"), this));
    rangeRow->addWidget(to_);
    rangeRow->addStretch();

    const auto& variants = sprite.paletteVariants();
    palette_ = new QComboBox(this);
    palette_->setObjectName(QStringLiteral("paletteCombo"));
    palette_->addItem(tr("Original"));
    for (size_t i = 0; i < variants.size(); ++i)
        palette_->addItem(tr("Variação: %1").arg(variants[i].name.trimmed().isEmpty()
                                                     ? tr("Variação %1").arg(i + 1)
                                                     : variants[i].name));
    if (!variants.empty())
        palette_->addItem(tr("Cada variação num arquivo"));
    palette_->setEnabled(!variants.empty());
    palette_->setToolTip(tr("Cores originais, uma variação de paleta ou o original e cada variação num arquivo "
                            "com o nome dela"));

    sheetGroup_ = new QGroupBox(tr("Spritesheet"), this);
    sheetGroup_->setObjectName(QStringLiteral("sheetGroup"));
    layout_ = new QComboBox(sheetGroup_);
    layout_->setObjectName(QStringLiteral("layoutCombo"));
    layout_->addItems({tr("Em linha"), tr("Em coluna"), tr("Em grade")});
    columns_ = new QSpinBox(sheetGroup_);
    columns_->setObjectName(QStringLiteral("columnsSpin"));
    columns_->setRange(1, 999);
    spacing_ = new QSpinBox(sheetGroup_);
    spacing_->setObjectName(QStringLiteral("spacingSpin"));
    spacing_->setRange(0, 64);
    spacing_->setSuffix(tr(" px"));
    auto* sheetForm = new QFormLayout(sheetGroup_);
    sheetForm->addRow(tr("Disposição:"), layout_);
    sheetForm->addRow(tr("Colunas:"), columns_);
    sheetForm->addRow(tr("Espaçamento:"), spacing_);

    size_ = new QLabel(this);
    size_->setObjectName(QStringLiteral("sizeLabel"));

    auto* form = new QFormLayout;
    form->addRow(tr("Tipo:"), kind_);
    form->addRow(tr("Arquivo:"), pathRow);
    form->addRow(tr("Escala:"), scale_);
    form->addRow(QString(), visibleOnly_);
    form->addRow(tr("Quadros:"), frames_);
    form->addRow(QString(), rangeRow);
    form->addRow(tr("Paleta:"), palette_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->setObjectName(QStringLiteral("buttons"));
    ok_ = buttons->button(QDialogButtonBox::Ok);
    ok_->setText(tr("Exportar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(touchDialogBody(this));
    layout->addLayout(form);
    layout->addWidget(sheetGroup_);
    layout->addWidget(size_);
    addDialogButtons(this, buttons);

    // Valores iniciais (o tipo antes do caminho, para não trocar a extensão pedida).
    kind_->setCurrentIndex(initial.kind == ExportKind::GodotTilemap && !canExportGodot(sprite) ? 0 : int(initial.kind));
    path_->setText(initial.path);
    scale_->setValue(initial.options.scale);
    visibleOnly_->setChecked(initial.options.visibleOnly);
    const int first = std::clamp(initial.options.firstFrame, 0, frames - 1);
    const int last = initial.options.lastFrame < 0 ? frames - 1 : std::clamp(initial.options.lastFrame, first, frames - 1);
    from_->setValue(first + 1);
    to_->setValue(last + 1);
    const int tagCount = int(tags.size());
    if (initial.tag >= 0 && initial.tag < tagCount)
        frames_->setCurrentIndex(initial.tag + 1);
    else if (initial.tag == kExportEachTag && tagCount > 0)
        frames_->setCurrentIndex(tagCount + 1);
    onFramesChanged();
    const int variantCount = int(variants.size());
    if (initial.variant >= 0 && initial.variant < variantCount)
        palette_->setCurrentIndex(initial.variant + 1);
    else if (initial.variant == kExportEachVariant && variantCount > 0)
        palette_->setCurrentIndex(variantCount + 1);
    layout_->setCurrentIndex(int(initial.sheet.layout));
    columns_->setValue(initial.sheet.columns);
    spacing_->setValue(initial.sheet.spacing);

    connect(kind_, &QComboBox::currentIndexChanged, this, &ExportDialog::onKindChanged);
    connect(browseButton, &QPushButton::clicked, this, &ExportDialog::browse);
    connect(frames_, &QComboBox::currentIndexChanged, this, &ExportDialog::onFramesChanged);
    connect(path_, &QLineEdit::textChanged, this, &ExportDialog::updateState);
    connect(from_, &QSpinBox::valueChanged, this, [this](int v) {
        if (to_->value() < v)
            to_->setValue(v);
        updateState();
    });
    connect(to_, &QSpinBox::valueChanged, this, [this](int v) {
        if (from_->value() > v)
            from_->setValue(v);
        updateState();
    });
    for (QSpinBox* s : {scale_, columns_, spacing_})
        connect(s, &QSpinBox::valueChanged, this, &ExportDialog::updateState);
    connect(layout_, &QComboBox::currentIndexChanged, this, &ExportDialog::updateState);
    updateState();
}

ExportKind ExportDialog::kind() const
{
    return ExportKind(std::max(kind_->currentIndex(), 0));
}

// Índice da tag escolhida, -1 (intervalo) ou kExportEachTag.
int ExportDialog::selectedTag() const
{
    const int index = frames_->currentIndex();
    const int tagCount = int(sprite_.tags().size());
    if (index <= 0 || tagCount == 0)
        return -1;
    return index <= tagCount ? index - 1 : kExportEachTag;
}

ExportRequest ExportDialog::request() const
{
    ExportRequest r;
    r.kind = kind();
    r.path = path_->text().trimmed();
    r.options.scale = scale_->value();
    r.options.visibleOnly = visibleOnly_->isChecked();
    r.options.firstFrame = from_->value() - 1;
    r.options.lastFrame = to_->value() - 1;
    r.sheet.layout = SheetLayout(std::max(layout_->currentIndex(), 0));
    r.sheet.columns = columns_->value();
    r.sheet.spacing = spacing_->value();
    const bool godot = r.kind == ExportKind::GodotTilemap; // o mapa, sem quadros nem variações
    r.tag = godot ? -1 : selectedTag();
    r.variant = godot ? -1 : selectedVariant();
    r.options.paletteVariant = std::max(r.variant, -1);
    return r;
}

// Índice da variação escolhida, -1 (original) ou kExportEachVariant.
int ExportDialog::selectedVariant() const
{
    const int index = palette_->currentIndex();
    const int count = int(sprite_.paletteVariants().size());
    if (index <= 0 || count == 0)
        return -1;
    return index <= count ? index - 1 : kExportEachVariant;
}

void ExportDialog::onKindChanged()
{
    path_->setText(withExtension(path_->text(), extensionFor(kind())));
    updateState();
}

// Uma tag trava de/até no intervalo dela; cada tag também trava (cada arquivo usa a sua).
void ExportDialog::onFramesChanged()
{
    const int tag = selectedTag();
    if (tag >= 0) {
        const FrameTag& t = sprite_.tags().at(size_t(tag));
        from_->setValue(t.from + 1);
        to_->setValue(t.to + 1);
    }
    updateState();
}

void ExportDialog::browse()
{
    if (!askPath)
        return;
    QString chosen = askPath(path_->text().trimmed(), kind());
    if (chosen.isEmpty())
        return;
    if (QFileInfo(chosen).suffix().isEmpty())
        chosen = withExtension(chosen, extensionFor(kind()));
    path_->setText(chosen);
}

void ExportDialog::updateState()
{
    const bool sheet = kind() == ExportKind::Spritesheet;
    const bool godot = kind() == ExportKind::GodotTilemap;
    sheetGroup_->setEnabled(sheet);
    columns_->setEnabled(layout_->currentIndex() == int(SheetLayout::Grid));
    scale_->setEnabled(!godot);
    visibleOnly_->setEnabled(!godot);
    frames_->setEnabled(!godot && !sprite_.tags().empty());
    palette_->setEnabled(!godot && !sprite_.paletteVariants().empty());
    from_->setEnabled(!godot && selectedTag() == -1);
    to_->setEnabled(!godot && selectedTag() == -1);

    const ExportRequest r = request();
    QString text;
    bool tooLarge = false;
    if (godot) {
        const QStringList paths = godotExportPaths(r.path.isEmpty() ? QStringLiteral("mapa") : r.path);
        text = tr("3 arquivos: %1, %2 e %3")
                   .arg(QFileInfo(paths[2]).fileName(), QFileInfo(paths[1]).fileName(), QFileInfo(paths[0]).fileName());
    } else if (r.tag == kExportEachTag) {
        // O maior resultado entre as tags; grande demais se alguma passa do limite.
        QSize largest(0, 0);
        for (const FrameTag& t : sprite_.tags()) {
            const ExportOptions options = tagExportOptions(r.options, t, r.kind);
            const QSize size = exportResultSize(sprite_, r.kind, options, r.sheet);
            if (qint64(size.width()) * size.height() > qint64(largest.width()) * largest.height())
                largest = size;
            tooLarge = tooLarge || !exportSizeError(sprite_, r.kind, options, r.sheet).isEmpty();
        }
        const int count = int(sprite_.tags().size());
        const bool sequence = r.kind == ExportKind::PngSequence;
        text = (count == 1 ? (sequence ? tr("1 sequência") : tr("1 arquivo"))
                           : (sequence ? tr("%1 sequências") : tr("%1 arquivos")).arg(count))
               + tr(" — o maior: %1×%2 px").arg(largest.width()).arg(largest.height());
    } else {
        // Uma tag exporta como a janela fará (no GIF, com os quadros no sentido dela).
        const ExportOptions options =
            r.tag >= 0 ? tagExportOptions(r.options, sprite_.tags().at(size_t(r.tag)), r.kind) : r.options;
        const QSize result = exportResultSize(sprite_, r.kind, options, r.sheet);
        tooLarge = !exportSizeError(sprite_, r.kind, options, r.sheet).isEmpty();
        text = tr("Resultado: %1×%2 px").arg(result.width()).arg(result.height());
    }
    if (tooLarge)
        text += tr(" — grande demais para exportar");
    size_->setText(text);
    ok_->setEnabled(!r.path.isEmpty() && !tooLarge);
}
