#include "ThemeManager.h"

#include "Fonts.h"
#include "UiMode.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QtDebug>

#include <algorithm>

namespace {

const QString kThemeKey = QStringLiteral("aparencia/tema");
const QString kEffectsKey = QStringLiteral("aparencia/efeitos");
const QString kDefaultTheme = QStringLiteral("cripta");
constexpr int kTickMs = 33;

} // namespace

ThemeManager::ThemeManager(QObject* parent, const QString& userDir, EffectsLevel defaultLevel)
    : QObject(parent)
{
    registerBundledFonts();
    for (const char* id : {"cripta", "grimorio"}) {
        QString error;
        std::optional<Theme> t = loadTheme(QStringLiteral(":/themes/") + QLatin1String(id), &error);
        if (!t)
            qFatal("Tema embutido \"%s\" inválido: %s", id, qPrintable(error));
        themes_.push_back(std::make_unique<Theme>(std::move(*t)));
    }
    loadUserThemes(userDir);

    QSettings settings;
    current_ = find(settings.value(kThemeKey).toString());
    if (!current_)
        current_ = find(kDefaultTheme);
    level_ = effectsLevelFromKey(settings.value(kEffectsKey).toString()).value_or(defaultLevel);

    clock_ = new QTimer(this);
    clock_->setInterval(kTickMs);
    connect(clock_, &QTimer::timeout, this, [this] { emit tick(elapsed_.elapsed() / 1000.0); });
    elapsed_.start();
    apply();
    updateClock();
}

ThemeManager::~ThemeManager() = default;

QString ThemeManager::defaultUserDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/temas");
}

void ThemeManager::loadUserThemes(const QString& dir)
{
    if (dir.isEmpty())
        return;
    std::vector<std::unique_ptr<Theme>> user;
    const QFileInfoList folders = QDir(dir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& folder : folders) {
        QString error;
        std::optional<Theme> t = loadTheme(folder.absoluteFilePath(), &error);
        if (t && (find(t->id) || std::any_of(user.begin(), user.end(), [&](const auto& u) { return u->id == t->id; }))) {
            error = tr("Já existe um tema com o identificador \"%1\".").arg(t->id);
            t.reset();
        }
        if (!t) {
            loadErrors_ << folder.fileName() + QStringLiteral(": ") + error;
            qWarning("Tema ignorado: %s", qPrintable(loadErrors_.constLast()));
            continue;
        }
        user.push_back(std::make_unique<Theme>(std::move(*t)));
    }
    std::sort(user.begin(), user.end(),
              [](const auto& a, const auto& b) { return QString::localeAwareCompare(a->name, b->name) < 0; });
    for (auto& t : user)
        themes_.push_back(std::move(t));
}

QList<const Theme*> ThemeManager::themes() const
{
    QList<const Theme*> out;
    for (const auto& t : themes_)
        out << t.get();
    return out;
}

const Theme* ThemeManager::find(const QString& id) const
{
    for (const auto& t : themes_)
        if (t->id == id)
            return t.get();
    return nullptr;
}

const Theme& ThemeManager::current() const
{
    return *current_;
}

bool ThemeManager::setTheme(const QString& id)
{
    const Theme* t = find(id);
    if (!t)
        return false;
    if (t == current_)
        return true;
    current_ = t;
    QSettings().setValue(kThemeKey, t->id);
    apply();
    emit themeChanged(*current_);
    return true;
}

void ThemeManager::setEffectsLevel(EffectsLevel level)
{
    if (level == level_)
        return;
    level_ = level;
    QSettings().setValue(kEffectsKey, effectsLevelKey(level));
    updateClock();
    emit effectsLevelChanged(level_);
}

void ThemeManager::setPaused(bool paused)
{
    if (paused == paused_)
        return;
    paused_ = paused;
    updateClock();
}

bool ThemeManager::clockRunning() const
{
    return clock_->isActive();
}

void ThemeManager::updateClock()
{
    const bool run = level_ != EffectsLevel::Off && !paused_;
    if (run && !clock_->isActive())
        clock_->start();
    else if (!run)
        clock_->stop();
}

void ThemeManager::apply()
{
    auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!app)
        return;
    QFont font(current_->textFont);
    font.setPixelSize(current_->textSize);
    QApplication::setFont(font);
    QApplication::setPalette(themePalette(*current_));
    app->setStyleSheet(renderStyleSheet(*current_) + (touchUi() ? touchStyleSheet() : QString()));
}
