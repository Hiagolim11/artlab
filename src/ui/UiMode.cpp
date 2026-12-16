#include "UiMode.h"

#include <QSettings>
#include <QString>

namespace {

const QString kModeKey = QStringLiteral("interface/modo");
const QString kPenOnlyKey = QStringLiteral("interface/so_caneta");

bool gTouchUi = false;

QString modeKey(InterfaceMode mode)
{
    switch (mode) {
    case InterfaceMode::Classic:
        return QStringLiteral("classica");
    case InterfaceMode::Touch:
        return QStringLiteral("toque");
    case InterfaceMode::Automatic:
        break;
    }
    return QStringLiteral("automatica");
}

} // namespace

InterfaceMode loadInterfaceMode()
{
    const QString key = QSettings().value(kModeKey).toString();
    for (InterfaceMode mode : {InterfaceMode::Classic, InterfaceMode::Touch})
        if (key == modeKey(mode))
            return mode;
    return InterfaceMode::Automatic;
}

void saveInterfaceMode(InterfaceMode mode)
{
    QSettings().setValue(kModeKey, modeKey(mode));
}

bool loadPenOnly()
{
    return QSettings().value(kPenOnlyKey, false).toBool();
}

void savePenOnly(bool on)
{
    QSettings().setValue(kPenOnlyKey, on);
}

bool isAndroid()
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

bool resolveTouch(InterfaceMode mode, bool android)
{
    switch (mode) {
    case InterfaceMode::Classic:
        return false;
    case InterfaceMode::Touch:
        return true;
    case InterfaceMode::Automatic:
        break;
    }
    return android;
}

bool touchUi()
{
    return gTouchUi;
}

void setTouchUi(bool on)
{
    gTouchUi = on;
}

MainWindowOptions MainWindowOptions::fromSettings()
{
    MainWindowOptions o;
    o.android = isAndroid();
    o.touch = resolveTouch(loadInterfaceMode(), o.android);
    return o;
}
