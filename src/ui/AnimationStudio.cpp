#include "AnimationStudio.h"

#include "ApiKeyStore.h"
#include "DialogPresentation.h"
#include "Document.h"
#include "FrameOps.h"
#include "PixelLabClient.h"
#include "PromptTranslate.h"
#include "Sprite.h"
#include "StudioWidgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QShowEvent>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString generationsText(double n)
{
    const QString number = QLocale().toString(n, 'g', 12);
    return n == 1.0 ? QObject::tr("%1 geração").arg(number) : QObject::tr("%1 gerações").arg(number);
}

QString modelName(PixelLabModel m)
{
    return m == PixelLabModel::TextV3 ? QStringLiteral("v3") : QStringLiteral("PixMiniMax");
}

} // namespace

AnimationStudio::AnimationStudio(ApiKeyStore* keys, PixelLabClient* client, QWidget* parent)
    : QWidget(parent)
    , keys_(keys)
    , client_(client)
{
    setObjectName(QStringLiteral("animation-studio"));
    confirmCost = [this](const QString& text) {
        if (skipConfirm_)
            return true;
        QMessageBox box(QMessageBox::Question, tr("Gerar com IA"), text, QMessageBox::NoButton, this);
        QPushButton* go = box.addButton(tr("Gerar"), QMessageBox::AcceptRole);
        box.addButton(tr("Cancelar"), QMessageBox::RejectRole);
        auto* again = new QCheckBox(tr("Não perguntar de novo nesta sessão"), &box);
        box.setCheckBox(again);
        execDialog(box);
        if (box.clickedButton() != go)
            return false;
        skipConfirm_ = again->isChecked();
        return true;
    };
    showError = [this](const QString& message) { QMessageBox::warning(this, tr("Estúdio de Animação"), message); };

    buildUi();

    elapsedTimer_.setInterval(1000);
    connect(&elapsedTimer_, &QTimer::timeout, this, [this] {
        const int s = client_->elapsedSeconds();
        progress_->setText(tr("Gerando… %1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0')));
    });
    connect(client_, &PixelLabClient::animationReady, this, &AnimationStudio::onAnimationReady);
    connect(client_, &PixelLabClient::animationFailed, this, &AnimationStudio::onAnimationFailed);
    connect(client_, &PixelLabClient::cancelled, this, &AnimationStudio::onCancelled);
    connect(client_, &PixelLabClient::balanceReady, this, [this](const PixelLabBalance& b) {
        balance_ = b;
        balanceLabel_->setText(tr("PixelLab: %1").arg(generationsText(b.remaining)));
        balanceLabel_->setVisible(keys_->hasKey());
    });
    connect(client_, &PixelLabClient::balanceFailed, this, [this](const QString&) {
        balance_.reset();
        balanceLabel_->setText(tr("PixelLab: saldo indisponível"));
        balanceLabel_->setVisible(keys_->hasKey());
    });
    connect(keys_, &ApiKeyStore::changed, this, &AnimationStudio::onKeyChanged);
    onKeyChanged();
}

AnimationStudio::~AnimationStudio() = default;

void AnimationStudio::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(8);

    // Barra do alto: título, saldo e chave.
    auto* top = new QHBoxLayout;
    auto* title = new QLabel(tr("Estúdio de Animação"), this);
    title->setObjectName(QStringLiteral("heading"));
    top->addWidget(title);
    top->addStretch(1);
    balanceLabel_ = new QLabel(this);
    balanceLabel_->setObjectName(QStringLiteral("studio-balance"));
    balanceLabel_->hide();
    top->addWidget(balanceLabel_);
    auto* keyButton = new QPushButton(tr("Chave…"), this);
    keyButton->setObjectName(QStringLiteral("studio-key"));
    connect(keyButton, &QPushButton::clicked, this, &AnimationStudio::keyRequested);
    top->addWidget(keyButton);
    root->addLayout(top);

    auto* middle = new QHBoxLayout;
    middle->setSpacing(8);

    // Quadro base.
    auto* baseBox = new QGroupBox(tr("Quadro base"), this);
    auto* baseLayout = new QVBoxLayout(baseBox);
    auto* baseRow = new QHBoxLayout;
    baseRow->addWidget(new QLabel(tr("Quadro"), baseBox));
    baseFrame_ = new QSpinBox(baseBox);
    baseFrame_->setObjectName(QStringLiteral("studio-base-frame"));
    baseFrame_->setRange(1, 1);
    baseRow->addWidget(baseFrame_);
    baseRow->addStretch(1);
    baseLayout->addLayout(baseRow);
    baseView_ = new StudioPreview(baseBox);
    baseView_->setObjectName(QStringLiteral("studio-base-image"));
    baseLayout->addWidget(baseView_, 1);
    auto* baseNote = new QLabel(tr("A pose de partida: as camadas visíveis desse quadro."), baseBox);
    baseNote->setWordWrap(true);
    baseNote->setEnabled(false);
    baseLayout->addWidget(baseNote);
    connect(baseFrame_, &QSpinBox::valueChanged, this, [this] { refreshBase(); });
    middle->addWidget(baseBox, 1);

    // Prévia.
    auto* previewBox = new QGroupBox(tr("Prévia"), this);
    auto* previewLayout = new QVBoxLayout(previewBox);
    preview_ = new StudioPreview(previewBox);
    preview_->setObjectName(QStringLiteral("studio-preview"));
    previewLayout->addWidget(preview_, 1);
    middle->addWidget(previewBox, 2);

    // Ações.
    auto* actionsBox = new QGroupBox(tr("Ações"), this);
    auto* actions = new QVBoxLayout(actionsBox);
    actions->addWidget(new QLabel(tr("Prontas:"), actionsBox));
    auto* chipGrid = new QGridLayout;
    chipGrid->setSpacing(4);
    chips_ = {
        {QStringLiteral("parado"), tr("Parado"), QStringLiteral("idle breathing")},
        {QStringLiteral("andar"), tr("Andar"), QStringLiteral("walking")},
        {QStringLiteral("correr"), tr("Correr"), QStringLiteral("running")},
        {QStringLiteral("pular"), tr("Pular"), QStringLiteral("jumping")},
        {QStringLiteral("atacar"), tr("Atacar"), QStringLiteral("sword attack")},
        {QStringLiteral("rolar"), tr("Rolar"), QStringLiteral("rolling")},
        {QStringLiteral("esquivar"), tr("Esquivar"), QStringLiteral("dodging")},
        {QStringLiteral("dano"), tr("Levar dano"), QStringLiteral("getting hit")},
        {QStringLiteral("morrer"), tr("Morrer"), QStringLiteral("dying and falling down")},
        {QStringLiteral("comemorar"), tr("Comemorar"), QStringLiteral("celebrating victory")},
    };
    for (size_t i = 0; i < chips_.size(); ++i) {
        auto* b = new QToolButton(actionsBox);
        b->setObjectName(QStringLiteral("studio-action-") + chips_[i].id);
        b->setText(chips_[i].label);
        b->setToolTip(tr("Vai para o PixelLab como \"%1\"").arg(chips_[i].english));
        b->setCheckable(true);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        chips_[i].button = b;
        connect(b, &QToolButton::toggled, this, [this, b](bool on) { onChipToggled(b, on); });
        chipGrid->addWidget(b, int(i) / 3, int(i) % 3);
    }
    actions->addLayout(chipGrid);

    actions->addSpacing(4);
    actions->addWidget(new QLabel(tr("Texto livre (IA):"), actionsBox));
    prompt_ = new QLineEdit(actionsBox);
    prompt_->setObjectName(QStringLiteral("studio-prompt"));
    prompt_->setPlaceholderText(tr("Ex.: lançando uma bola de fogo"));
    connect(prompt_, &QLineEdit::textChanged, this, &AnimationStudio::onPromptChanged);
    actions->addWidget(prompt_);
    auto* englishLabel = new QLabel(tr("Vai para o PixelLab assim:"), actionsBox);
    englishLabel->setEnabled(false);
    actions->addWidget(englishLabel);
    english_ = new QLineEdit(actionsBox);
    english_->setObjectName(QStringLiteral("studio-english"));
    connect(english_, &QLineEdit::textChanged, this, [this] { updateAiState(); });
    actions->addWidget(english_);
    unknown_ = new QLabel(actionsBox);
    unknown_->setObjectName(QStringLiteral("studio-unknown"));
    unknown_->setWordWrap(true);
    unknown_->hide();
    actions->addWidget(unknown_);

    auto* options = new QGridLayout;
    options->addWidget(new QLabel(tr("Quadros"), actionsBox), 0, 0);
    frames_ = new QSpinBox(actionsBox);
    frames_->setObjectName(QStringLiteral("studio-frames"));
    options->addWidget(frames_, 0, 1);
    options->addWidget(new QLabel(tr("Modelo"), actionsBox), 0, 2);
    model_ = new QComboBox(actionsBox);
    model_->setObjectName(QStringLiteral("studio-model"));
    model_->addItem(tr("v3 (mais rápido)"));
    model_->addItem(QStringLiteral("PixMiniMax"));
    options->addWidget(model_, 0, 3);
    options->addWidget(new QLabel(tr("ms"), actionsBox), 1, 0);
    ms_ = new QSpinBox(actionsBox);
    ms_->setObjectName(QStringLiteral("studio-ms"));
    ms_->setRange(kMinFrameMs, kMaxFrameMs);
    ms_->setValue(100);
    options->addWidget(ms_, 1, 1);
    actions->addLayout(options);
    {
        const PixelLabLimits l = pixelLabLimits(PixelLabModel::TextV3);
        frames_->setRange(l.minFrames, l.maxFrames);
        frames_->setSingleStep(l.step);
        frames_->setValue(8);
    }
    connect(model_, &QComboBox::currentIndexChanged, this, &AnimationStudio::onModelChanged);
    connect(frames_, &QSpinBox::valueChanged, this, [this] { updateAiState(); });

    enhance_ = new QCheckBox(tr("Melhorar o texto"), actionsBox);
    enhance_->setObjectName(QStringLiteral("studio-enhance"));
    enhance_->setToolTip(tr("O PixelLab reescreve o inglês numa descrição de movimento mais rica."));
    actions->addWidget(enhance_);
    snap_ = new QCheckBox(tr("Prender às cores do sprite"), actionsBox);
    snap_->setObjectName(QStringLiteral("studio-snap"));
    snap_->setChecked(true);
    actions->addWidget(snap_);

    generateAi_ = new QPushButton(tr("Gerar com IA"), actionsBox);
    generateAi_->setObjectName(QStringLiteral("studio-generate-ai"));
    connect(generateAi_, &QPushButton::clicked, this, &AnimationStudio::generateAi);
    actions->addWidget(generateAi_);
    aiReason_ = new QLabel(actionsBox);
    aiReason_->setObjectName(QStringLiteral("studio-ai-reason"));
    aiReason_->setWordWrap(true);
    actions->addWidget(aiReason_);

    progressBox_ = new QWidget(actionsBox);
    auto* progressRow = new QHBoxLayout(progressBox_);
    progressRow->setContentsMargins(0, 0, 0, 0);
    progress_ = new QLabel(progressBox_);
    progress_->setObjectName(QStringLiteral("studio-progress"));
    progressRow->addWidget(progress_, 1);
    auto* cancel = new QPushButton(tr("Cancelar"), progressBox_);
    cancel->setObjectName(QStringLiteral("studio-cancel"));
    connect(cancel, &QPushButton::clicked, client_, &PixelLabClient::cancel);
    progressRow->addWidget(cancel);
    progressBox_->hide();
    actions->addWidget(progressBox_);
    actions->addStretch(1);
    middle->addWidget(actionsBox, 2);
    root->addLayout(middle, 1);

    // Tomadas.
    auto* takesBox = new QGroupBox(tr("Tomadas"), this);
    auto* takesLayout = new QHBoxLayout(takesBox);
    takesList_ = new TakesList(takesBox);
    takesList_->setObjectName(QStringLiteral("studio-takes"));
    connect(takesList_, &QListWidget::currentRowChanged, this, [this] { showSelectedTake(); });
    takesLayout->addWidget(takesList_, 1);
    auto* takeButtons = new QVBoxLayout;
    add_ = new QPushButton(tr("Adicionar ao projeto"), takesBox);
    add_->setObjectName(QStringLiteral("studio-add"));
    regenerate_ = new QPushButton(tr("Gerar de novo"), takesBox);
    regenerate_->setObjectName(QStringLiteral("studio-regenerate"));
    delete_ = new QPushButton(tr("Apagar"), takesBox);
    delete_->setObjectName(QStringLiteral("studio-delete"));
    connect(add_, &QPushButton::clicked, this, &AnimationStudio::addSelected);
    connect(regenerate_, &QPushButton::clicked, this, &AnimationStudio::regenerateSelected);
    connect(delete_, &QPushButton::clicked, this, &AnimationStudio::deleteSelected);
    takeButtons->addWidget(add_);
    takeButtons->addWidget(regenerate_);
    takeButtons->addWidget(delete_);
    takeButtons->addStretch(1);
    takesLayout->addLayout(takeButtons);
    root->addWidget(takesBox);

    showSelectedTake();
}

void AnimationStudio::setDocument(Document* doc)
{
    if (doc == doc_)
        return;
    if (pending_)
        client_->cancel(); // o resultado seria de outro documento: não gastar à toa
    pending_.reset();
    ++docSerial_;
    if (doc_)
        doc_->disconnect(this);
    doc_ = doc;
    takes_.clear();
    takeJobs_.clear();
    if (doc_) {
        connect(doc_, &Document::pixelsChanged, this, [this] { scheduleBaseRefresh(); });
        connect(doc_, &Document::framesChanged, this, [this] { scheduleBaseRefresh(); });
        connect(doc_, &Document::layersChanged, this, [this] { scheduleBaseRefresh(); });
        connect(doc_, &Document::sizeChanged, this, [this] { scheduleBaseRefresh(); });
    }
    {
        const QSignalBlocker block(baseFrame_);
        baseFrame_->setRange(1, doc_ ? doc_->sprite().frameCount() : 1);
        baseFrame_->setValue(1);
    }
    refreshBase();
    refreshTakes(-1);
}

void AnimationStudio::setCurrentLayer(int layer)
{
    currentLayer_ = layer;
}

bool AnimationStudio::hasPendingWork() const
{
    return !takes_.empty() || pending_.has_value();
}

void AnimationStudio::showEvent(QShowEvent* ev)
{
    QWidget::showEvent(ev);
    if (baseDirty_)
        refreshBase();
    if (!ev->spontaneous() && keys_->hasKey())
        client_->fetchBalance(); // saldo atualizado a cada vez que o Estúdio abre
}

void AnimationStudio::onKeyChanged()
{
    client_->setApiKey(keys_->key());
    balanceLabel_->setVisible(keys_->hasKey() && !balanceLabel_->text().isEmpty());
    if (!keys_->hasKey())
        balance_.reset();
    else if (isVisible()) // fechado, não fala com o PixelLab: o saldo vem ao abrir (showEvent)
        client_->fetchBalance();
    updateAiState();
}

void AnimationStudio::scheduleBaseRefresh()
{
    baseDirty_ = true;
    if (isVisible())
        QTimer::singleShot(0, this, [this] {
            if (baseDirty_)
                refreshBase();
        });
}

void AnimationStudio::refreshBase()
{
    baseDirty_ = false;
    if (!doc_) {
        base_ = QImage();
        crop_ = QRect();
    } else {
        const int frames = doc_->sprite().frameCount();
        if (baseFrame_->maximum() != frames) {
            const QSignalBlocker block(baseFrame_);
            baseFrame_->setRange(1, frames);
        }
        base_ = studioBaseImage(doc_->sprite(), baseFrame_->value() - 1);
        crop_ = aiCropRect(base_);
    }
    baseView_->setFrames(base_.isNull() ? std::vector<QImage>{} : std::vector<QImage>{base_}, 100);
    if (selectedTake() < 0)
        showSelectedTake();
    updateAiState();
}

void AnimationStudio::onPromptChanged(const QString& text)
{
    if (text.trimmed().isEmpty()) {
        english_->clear();
        unknown_->hide();
        updateAiState();
        return;
    }
    const PromptTranslation t = translatePrompt(text);
    english_->setText(t.english);
    if (t.unknown.isEmpty()) {
        unknown_->hide();
    } else {
        unknown_->setText(tr("Não sei traduzir: %1 — confira o inglês").arg(t.unknown.join(QStringLiteral(", "))));
        unknown_->show();
    }
    updateAiState();
}

void AnimationStudio::onModelChanged()
{
    const PixelLabLimits l = pixelLabLimits(currentModel());
    const QSignalBlocker block(frames_);
    int v = frames_->value();
    v = ((v + l.step - 1) / l.step) * l.step;
    frames_->setRange(l.minFrames, l.maxFrames);
    frames_->setSingleStep(l.step);
    frames_->setValue(std::clamp(v, l.minFrames, l.maxFrames));
    updateAiState();
}

void AnimationStudio::onChipToggled(QToolButton* button, bool checked)
{
    if (checked)
        for (const Chip& c : chips_)
            if (c.button != button && c.button->isChecked()) {
                const QSignalBlocker block(c.button);
                c.button->setChecked(false);
            }
    updateAiState();
}

PixelLabModel AnimationStudio::currentModel() const
{
    return model_->currentIndex() == 1 ? PixelLabModel::PixMiniMax : PixelLabModel::TextV3;
}

QString AnimationStudio::currentAction() const
{
    const QString typed = english_->text().simplified();
    if (!typed.isEmpty())
        return typed;
    for (const Chip& c : chips_)
        if (c.button->isChecked())
            return c.english;
    return {};
}

QString AnimationStudio::currentTakeName() const
{
    const QStringList words = prompt_->text().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (!words.isEmpty())
        return words.mid(0, 3).join(QLatin1Char(' '));
    if (english_->text().simplified().isEmpty())
        for (const Chip& c : chips_)
            if (c.button->isChecked())
                return c.id;
    return english_->text().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).mid(0, 3).join(QLatin1Char(' '));
}

QString AnimationStudio::aiBlockReason() const
{
    if (!keys_->hasKey())
        return tr("Cole sua chave do PixelLab em Preferências › IA.");
    if (!doc_)
        return tr("Abra um sprite para animar.");
    if (pending_ || client_->isBusy())
        return tr("Espere a geração atual terminar.");
    if (base_.isNull() || characterBounds(base_).isNull())
        return tr("O quadro base está vazio: desenhe o personagem ou escolha outro quadro.");
    if (crop_.isNull())
        return tr("O personagem é maior que 256×256 px: a IA do PixelLab não consegue animar.");
    if (currentAction().isEmpty())
        return tr("Escolha uma ação pronta ou escreva o que ele faz.");
    return checkAnimationRequest(currentModel(), crop_.size(), frames_->value());
}

void AnimationStudio::updateAiState()
{
    if (!generateAi_)
        return;
    const QString reason = aiBlockReason();
    generateAi_->setEnabled(reason.isEmpty());
    aiReason_->setText(reason);
    aiReason_->setVisible(!reason.isEmpty());
    const std::optional<double> cost =
        crop_.isNull() ? std::nullopt : estimatedGenerations(currentModel(), crop_.size(), frames_->value());
    generateAi_->setText(cost ? tr("Gerar com IA — ≈ %1").arg(generationsText(*cost)) : tr("Gerar com IA"));
    const int take = selectedTake();
    add_->setEnabled(take >= 0 && doc_);
    delete_->setEnabled(take >= 0);
    regenerate_->setEnabled(take >= 0 && takeJobs_[size_t(take)].has_value() && keys_->hasKey() && !pending_
                            && !client_->isBusy());
}

void AnimationStudio::generateAi()
{
    if (baseDirty_)
        refreshBase();
    if (!aiBlockReason().isEmpty())
        return;
    AiJob job;
    job.request.model = currentModel();
    job.request.firstFrame = cropPadded(base_, crop_);
    job.request.action = currentAction();
    job.request.frames = frames_->value();
    job.request.enhance = enhance_->isChecked();
    job.crop = crop_;
    job.name = currentTakeName();
    job.snap = snap_->isChecked();
    job.frameMs = ms_->value();
    startJob(std::move(job));
}

void AnimationStudio::startJob(AiJob job)
{
    if (!doc_ || pending_ || client_->isBusy())
        return;
    const std::optional<double> cost = estimatedGenerations(job.request.model, job.crop.size(), job.request.frames);
    QString text = tr("Gerar \"%1\" com o PixelLab (%2 quadros, %3)?")
                       .arg(job.request.action)
                       .arg(job.request.frames)
                       .arg(modelName(job.request.model));
    text += QLatin1Char('\n');
    text += cost ? tr("Custo: ≈ %1.").arg(generationsText(*cost)) : tr("Custo: informado ao terminar.");
    if (balance_)
        text += QLatin1Char(' ') + tr("Saldo: %1.").arg(generationsText(balance_->remaining));
    if (confirmCost && !confirmCost(text))
        return;
    job.docSerial = docSerial_;
    if (!client_->startAnimation(job.request)) {
        showError(tr("O PixelLab já está fazendo outra tarefa sua. Espere ela terminar."));
        return;
    }
    pending_ = std::move(job);
    setRunning(true);
}

void AnimationStudio::setRunning(bool running)
{
    progressBox_->setVisible(running);
    if (running) {
        progress_->setText(tr("Gerando… 0:00"));
        elapsedTimer_.start();
    } else {
        elapsedTimer_.stop();
    }
    updateAiState();
}

void AnimationStudio::onAnimationReady(const PixelLabJob& job)
{
    if (!pending_)
        return;
    AiJob done = std::move(*pending_);
    pending_.reset();
    setRunning(false);
    if (done.docSerial != docSerial_ || !doc_)
        return; // chegou depois de trocar de documento
    StudioTake take;
    take.name = done.name;
    take.source = done.request.model == PixelLabModel::TextV3 ? tr("IA v3") : tr("IA PixMiniMax");
    take.frameMs = done.frameMs;
    take.charged = job.charged;
    const QList<QRgb> palette = doc_->sprite().palette().colors();
    for (const QImage& img : job.images) {
        const QImage colored = done.snap ? snapToPalette(img, palette) : img;
        take.frames.push_back(placeResult(colored, done.crop, doc_->sprite().size()));
    }
    takes_.push_back(std::move(take));
    takeJobs_.push_back(std::move(done));
    refreshTakes(int(takes_.size()) - 1);
    if (keys_->hasKey())
        client_->fetchBalance();
}

void AnimationStudio::onAnimationFailed(const QString& message)
{
    if (!pending_)
        return;
    pending_.reset();
    setRunning(false);
    showError(message);
}

void AnimationStudio::onCancelled()
{
    if (!pending_)
        return;
    pending_.reset();
    setRunning(false);
}

int AnimationStudio::selectedTake() const
{
    const int row = takesList_ ? takesList_->currentRow() : -1;
    return row >= 0 && row < int(takes_.size()) ? row : -1;
}

void AnimationStudio::refreshTakes(int select)
{
    takesList_->setTakes(takes_, select);
    showSelectedTake();
}

void AnimationStudio::showSelectedTake()
{
    const int take = selectedTake();
    if (take >= 0)
        preview_->setFrames(takes_[size_t(take)].frames, takes_[size_t(take)].frameMs);
    else
        preview_->setFrames(base_.isNull() ? std::vector<QImage>{} : std::vector<QImage>{base_}, 100);
    updateAiState();
}

void AnimationStudio::addSelected()
{
    const int take = selectedTake();
    if (take < 0 || !doc_)
        return;
    QString tag;
    const int first = addTakeToProject(*doc_, takes_[size_t(take)], currentLayer_, &tag);
    if (first < 0) {
        showError(tr("Não deu para adicionar: o projeto chegou ao limite de quadros, camadas ou tamanho."));
        return;
    }
    takes_.erase(takes_.begin() + take);
    takeJobs_.erase(takeJobs_.begin() + take);
    refreshTakes(takes_.empty() ? -1 : std::min(take, int(takes_.size()) - 1));
    emit framesAdded(first);
}

void AnimationStudio::deleteSelected()
{
    const int take = selectedTake();
    if (take < 0)
        return;
    takes_.erase(takes_.begin() + take);
    takeJobs_.erase(takeJobs_.begin() + take);
    refreshTakes(takes_.empty() ? -1 : std::min(take, int(takes_.size()) - 1));
}

void AnimationStudio::regenerateSelected()
{
    const int take = selectedTake();
    if (take < 0 || !takeJobs_[size_t(take)])
        return;
    startJob(*takeJobs_[size_t(take)]);
}
