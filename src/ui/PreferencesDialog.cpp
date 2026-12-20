#include "PreferencesDialog.h"

#include "ApiKeyStore.h"
#include "DialogPresentation.h"
#include "PixelLabClient.h"
#include "ThemeManager.h"
#include "UiMode.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <qdrawutil.h>

namespace {

QFont pixelFont(const QString& family, int pixelSize)
{
    QFont f(family);
    f.setPixelSize(pixelSize);
    f.setStyleStrategy(QFont::NoAntialias);
    return f;
}

// Títulos com a fonte e a cor de título do tema (regras "QLabel#heading" e "QLabel#subheading" do style.qss).
QLabel* heading(const QString& text, const char* name, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QLatin1String(name));
    return l;
}

} // namespace

ThemeCard::ThemeCard(const Theme& theme, QWidget* parent)
    : QAbstractButton(parent)
    , theme_(theme)
    , panel_(theme.path(QStringLiteral("panel.png")))
    , skull_(theme.path(QStringLiteral("skull.png")))
{
    setObjectName(QStringLiteral("card-") + theme.id);
    setCheckable(true);
    setText(theme.name);
    setToolTip(theme.description);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void ThemeCard::setInUse(bool inUse)
{
    inUse_ = inUse;
    update();
}

QSize ThemeCard::sizeHint() const
{
    return QSize(300, 150);
}

void ThemeCard::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QRect r = rect();
    const QColor accent = theme_.color(QStringLiteral("accent"));
    const QColor edge = isChecked() ? accent : theme_.color(QStringLiteral("edge"));

    // Moldura (mais grossa e com brilho quando escolhido).
    p.fillRect(r, theme_.color(QStringLiteral("line")));
    if (isChecked()) {
        QColor glow = accent;
        glow.setAlpha(110);
        p.fillRect(r, glow);
    }
    const int border = isChecked() ? 3 : 2;
    const QRect inner = r.adjusted(border, border, -border, -border);
    p.fillRect(inner.adjusted(-1, -1, 1, 1), edge);
    p.fillRect(inner, theme_.color(QStringLiteral("panel")));

    // Prévia: fundo do tema, um painel com caveira e uma barra de destaque.
    const QRect preview(inner.left(), inner.top(), inner.width(), 78);
    p.save();
    p.setClipRect(preview);
    p.drawTiledPixmap(preview, QPixmap::fromImage(theme_.backdrop));
    if (!panel_.isNull()) {
        const QRect piece(preview.right() - 92, preview.top() + 10, 80, 58);
        const int s = theme_.panelSlice;
        const QMargins m(s, s, s, s);
        qDrawBorderPixmap(&p, piece, m, panel_, panel_.rect(), m, QTileRules(Qt::RepeatTile));
        p.fillRect(QRect(piece.left() + 12, piece.bottom() - 20, piece.width() - 24, 6), accent);
    }
    if (!skull_.isNull())
        p.drawPixmap(preview.left() + 14, preview.top() + 14, skull_);
    p.restore();
    p.fillRect(QRect(preview.left(), preview.bottom() + 1, preview.width(), 2), edge);

    // Nome e descrição.
    const QRect textArea = inner.adjusted(10, preview.height() + 6, -10, -6);
    QFont nameFont = pixelFont(theme_.headFont, theme_.headSize);
    p.setFont(nameFont);
    p.setPen(theme_.color(QStringLiteral("accent2")));
    const QFontMetrics nfm(nameFont);
    p.drawText(QRect(textArea.left(), textArea.top(), textArea.width(), nfm.height()), Qt::AlignLeft | Qt::AlignVCenter,
               nfm.elidedText(theme_.name, Qt::ElideRight, textArea.width()));
    QFont descFont = pixelFont(theme_.textFont, 13);
    p.setFont(descFont);
    p.setPen(theme_.color(QStringLiteral("muted")));
    p.drawText(textArea.adjusted(0, nfm.height() + 2, 0, 0), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
               theme_.description);

    if (inUse_) {
        const QString badge = tr("Em uso");
        QFont bf = pixelFont(theme_.textFont, 12);
        const QFontMetrics bfm(bf);
        const QRect b(inner.right() - bfm.horizontalAdvance(badge) - 18, inner.top() + 6,
                      bfm.horizontalAdvance(badge) + 12, bfm.height() + 4);
        p.fillRect(b.adjusted(-2, -2, 2, 2), QColor(0, 0, 0));
        p.fillRect(b, accent);
        p.setFont(bf);
        p.setPen(QColor(0x14, 0x0a, 0x05));
        p.drawText(b, Qt::AlignCenter, badge);
    }
    if (hasFocus()) {
        p.setPen(QPen(theme_.color(QStringLiteral("accent2")), 1, Qt::DotLine));
        p.drawRect(r.adjusted(1, 1, -2, -2));
    }
}

// ---------------------------------------------------------------------------------------------

PreferencesDialog::PreferencesDialog(ThemeManager* themes, QWidget* parent)
    : QDialog(parent)
    , themes_(themes)
    , cards_(new QButtonGroup(this))
{
    setWindowTitle(tr("Preferências"));
    auto* outer = new QVBoxLayout(touchDialogBody(this));
    outer->setContentsMargins(0, 0, 0, 0);
    tabs_ = new QTabWidget(this);
    tabs_->setTabBarAutoHide(true); // só Aparência: sem barra de abas
    outer->addWidget(tabs_);
    auto* appearance = new QWidget(tabs_);
    tabs_->addTab(appearance, tr("Aparência"));
    auto* layout = new QVBoxLayout(appearance);
    layout->setSpacing(10);
    layout->addWidget(heading(tr("Aparência"), "heading", this));

    layout->addWidget(heading(tr("Tema"), "subheading", this));
    auto* grid = new QGridLayout;
    grid->setSpacing(12);
    int i = 0;
    for (const Theme* t : themes_->themes()) {
        auto* card = new ThemeCard(*t, this);
        card->setChecked(t->id == themes_->current().id);
        card->setInUse(t->id == themes_->current().id);
        cards_->addButton(card);
        grid->addWidget(card, i / 2, i % 2);
        ++i;
    }
    cards_->setExclusive(true);
    layout->addLayout(grid);
    auto* note = new QLabel(tr("Troca na hora, sem reiniciar. Também em Ver › Tema."), this);
    note->setEnabled(false);
    layout->addWidget(note);

    layout->addSpacing(6);
    layout->addWidget(heading(tr("Efeitos visuais"), "subheading", this));
    auto* effects = new QGridLayout;
    effects->setHorizontalSpacing(16);
    struct Option
    {
        QRadioButton** radio;
        const char* name;
        QString text, description;
        EffectsLevel level;
    };
    const Option options[] = {
        {&full_, "effectsFull", tr("Completos"), tr("Tochas, brasas, sangue, velas e brilhos animados."), EffectsLevel::Full},
        {&reduced_, "effectsReduced", tr("Reduzidos"), tr("Só brilhos suaves, sem partículas."), EffectsLevel::Reduced},
        {&off_, "effectsOff", tr("Desligados"), tr("Interface parada, mesmo visual."), EffectsLevel::Off},
    };
    int row = 0;
    for (const Option& o : options) {
        auto* radio = new QRadioButton(o.text, this);
        radio->setObjectName(QLatin1String(o.name));
        radio->setChecked(themes_->effectsLevel() == o.level);
        *o.radio = radio;
        auto* desc = new QLabel(o.description, this);
        desc->setEnabled(false);
        effects->addWidget(radio, row, 0);
        effects->addWidget(desc, row, 1);
        ++row;
    }
    effects->setColumnStretch(1, 1);
    layout->addLayout(effects);

    // Interface: grupo próprio, para não disputar a marcação com os rádios dos efeitos.
    layout->addSpacing(6);
    layout->addWidget(heading(tr("Interface"), "subheading", this));
    auto* modes = new QButtonGroup(this);
    auto* modeRow = new QHBoxLayout;
    modeRow->setSpacing(16);
    const InterfaceMode mode = loadInterfaceMode();
    struct ModeOption
    {
        QRadioButton** radio;
        const char* name;
        QString text;
        InterfaceMode mode;
    };
    const ModeOption modeOptions[] = {
        {&uiClassic_, "ui-classic", tr("Clássica"), InterfaceMode::Classic},
        {&uiTouch_, "ui-touch", tr("Toque"), InterfaceMode::Touch},
    };
    for (const ModeOption& o : modeOptions) {
        auto* radio = new QRadioButton(o.text, this);
        radio->setObjectName(QLatin1String(o.name));
        modes->addButton(radio); // antes de marcar: sem grupo, desmarcaria os rádios dos efeitos
        radio->setChecked(mode == o.mode);
        modeRow->addWidget(radio);
        *o.radio = radio;
    }
    modeRow->addStretch(1);
    layout->addLayout(modeRow);
    auto* modeNote = new QLabel(tr("Vale ao abrir o ArtLab de novo."), this);
    modeNote->setEnabled(false);
    layout->addWidget(modeNote);
    penOnly_ = new QCheckBox(tr("Desenhar só com a caneta"), this);
    penOnly_->setObjectName(QStringLiteral("pen-only"));
    penOnly_->setChecked(loadPenOnly());
    layout->addWidget(penOnly_);
    layout->addStretch(1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    addDialogButtons(this, buttons);
}

QString PreferencesDialog::selectedTheme() const
{
    auto* card = qobject_cast<ThemeCard*>(cards_->checkedButton());
    return card ? card->themeId() : themes_->current().id;
}

EffectsLevel PreferencesDialog::selectedLevel() const
{
    if (off_->isChecked())
        return EffectsLevel::Off;
    if (reduced_->isChecked())
        return EffectsLevel::Reduced;
    return EffectsLevel::Full;
}

void PreferencesDialog::setAiServices(ApiKeyStore* keys, PixelLabClient* client)
{
    if (aiPage_ || !keys)
        return;
    keys_ = keys;
    testClient_ = new PixelLabClient(this);
    if (client)
        testClient_->setBaseUrl(client->baseUrl());

    aiPage_ = new QWidget(tabs_);
    auto* layout = new QVBoxLayout(aiPage_);
    layout->setSpacing(10);
    layout->addWidget(heading(tr("PixelLab"), "heading", aiPage_));
    auto* intro = new QLabel(
        tr("Cole a chave da sua conta do PixelLab (pixellab.ai › Conta › API). As gerações saem do seu plano."),
        aiPage_);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    aiKey_ = new QLineEdit(keys_->key(), aiPage_);
    aiKey_->setObjectName(QStringLiteral("ai-key"));
    aiKey_->setEchoMode(QLineEdit::Password);
    aiKey_->setPlaceholderText(tr("Cole aqui a chave do PixelLab"));
    layout->addWidget(aiKey_);
    auto* row = new QHBoxLayout;
    auto* test = new QPushButton(tr("Testar"), aiPage_);
    test->setObjectName(QStringLiteral("ai-test"));
    auto* forget = new QPushButton(tr("Esquecer chave"), aiPage_);
    forget->setObjectName(QStringLiteral("ai-forget"));
    row->addWidget(test);
    row->addWidget(forget);
    row->addStretch(1);
    layout->addLayout(row);
    aiStatus_ = new QLabel(aiPage_);
    aiStatus_->setObjectName(QStringLiteral("ai-status"));
    aiStatus_->setWordWrap(true);
    layout->addWidget(aiStatus_);
    auto* privacy = new QLabel(tr("A chave fica no cofre de senhas do sistema e só vai para o PixelLab."), aiPage_);
    privacy->setWordWrap(true);
    privacy->setEnabled(false);
    layout->addWidget(privacy);
    layout->addStretch(1);
    tabs_->addTab(aiPage_, tr("IA"));
    refreshAiStatus();

    connect(test, &QPushButton::clicked, this, [this] {
        const QString key = aiKey_->text().trimmed();
        if (key.isEmpty()) {
            aiStatus_->setText(tr("Cole a chave antes de testar."));
            return;
        }
        aiStatus_->setText(tr("Testando…"));
        testClient_->setApiKey(key);
        testClient_->fetchBalance();
    });
    connect(testClient_, &PixelLabClient::balanceReady, this, [this](const PixelLabBalance& b) {
        aiStatus_->setText(tr("Funciona! Restam %1 gerações.").arg(QLocale().toString(b.remaining, 'g', 12)));
    });
    connect(testClient_, &PixelLabClient::balanceFailed, this,
            [this](const QString& message) { aiStatus_->setText(message); });
    // O cofre pode responder com o diálogo já aberto: o campo não editado acompanha a chave que chegou (senão
    // "Aplicar" com o campo vazio apagaria a chave guardada).
    shownKey_ = keys_->key();
    connect(keys_, &ApiKeyStore::changed, this, [this] {
        if (aiKey_->text() == shownKey_)
            aiKey_->setText(keys_->key());
        shownKey_ = keys_->key();
        refreshAiStatus();
    });
    connect(forget, &QPushButton::clicked, this, [this] {
        keys_->forget();
        aiKey_->clear();
        refreshAiStatus();
    });
}

void PreferencesDialog::showAiTab()
{
    if (aiPage_)
        tabs_->setCurrentWidget(aiPage_);
}

void PreferencesDialog::refreshAiStatus()
{
    if (!aiStatus_ || !keys_)
        return;
    if (!keys_->hasKey())
        aiStatus_->setText(tr("Nenhuma chave."));
    else if (keys_->persistent())
        aiStatus_->setText(tr("Chave salva no cofre do sistema."));
    else
        aiStatus_->setText(tr("Sem cofre de senhas: a chave vale até fechar o ArtLab."));
}

void PreferencesDialog::accept()
{
    if (keys_ && aiKey_) {
        QString typed = aiKey_->text();
        typed.remove(QLatin1Char('\n')).remove(QLatin1Char('\r'));
        if (typed.trimmed() != keys_->key())
            keys_->setKey(typed);
    }
    themes_->setTheme(selectedTheme());
    themes_->setEffectsLevel(selectedLevel());
    saveInterfaceMode(uiTouch_->isChecked() ? InterfaceMode::Touch : InterfaceMode::Classic);
    savePenOnly(penOnly_->isChecked());
    QDialog::accept();
}
