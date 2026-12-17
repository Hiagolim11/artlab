#include "UiMode.h"

#include "TouchLayout.h"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSlider>
#include <QSettings>
#include <QString>

#include <algorithm>

namespace {

const QString kModeKey = QStringLiteral("interface/modo");
const QString kPenOnlyKey = QStringLiteral("interface/so_caneta");

bool gTouchUi = false;

QString modeKey(InterfaceMode mode)
{
    return mode == InterfaceMode::Touch ? QStringLiteral("toque") : QStringLiteral("classica");
}

} // namespace

InterfaceMode loadInterfaceMode()
{
    const QString key = QSettings().value(kModeKey).toString();
    return key == modeKey(InterfaceMode::Touch) ? InterfaceMode::Touch : InterfaceMode::Classic;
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
    o.touch = loadInterfaceMode() == InterfaceMode::Touch;
    return o;
}

void enlargeForTouch(QWidget* root)
{
    for (QWidget* w : root->findChildren<QWidget*>()) {
        // O campo de texto de dentro de uma caixa de número ou lista suspensa segue o dono.
        const bool inner = qobject_cast<QAbstractSpinBox*>(w->parentWidget()) || qobject_cast<QComboBox*>(w->parentWidget());
        if (!inner
            && (qobject_cast<QAbstractButton*>(w) || qobject_cast<QAbstractSpinBox*>(w) || qobject_cast<QComboBox*>(w)
                || qobject_cast<QLineEdit*>(w) || qobject_cast<QSlider*>(w)))
            w->setMinimumHeight(std::max(w->minimumHeight(), kTouchTarget));
    }
}

QString touchStyleSheet()
{
    // min-height é a altura do conteúdo: 36 + a borda de 6 px do botão dos temas, em cima e embaixo = 48.
    // + e − da paleta: a altura vem do painel (uma célula ao lado das cores, ou 48 embaixo).
    return QStringLiteral("\nQPushButton { min-height: %1px; }\nQMenu::item { min-height: %2px; }\n"
                          "QPushButton#addColorButton, QPushButton#removeColorButton { min-height: %3px; padding: 0px; }\n")
        .arg(kTouchTarget - 12)
        .arg(kTouchTarget)
        .arg(kTouchPaletteCell - 12);
}
