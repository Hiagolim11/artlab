#pragma once

#include "Theme.h"

#include <QAbstractButton>
#include <QDialog>
#include <QPixmap>

class QButtonGroup;
class QRadioButton;
class ThemeManager;

// Cartão de um tema: prévia (fundo, painel e destaque do tema), nome, descrição e o selo "Em uso".
// Marcável; objectName "card-<id>"; text() = nome; toolTip() = descrição.
class ThemeCard : public QAbstractButton
{
    Q_OBJECT
public:
    explicit ThemeCard(const Theme& theme, QWidget* parent = nullptr);
    QString themeId() const { return theme_.id; }
    void setInUse(bool inUse);
    bool inUse() const { return inUse_; }
    QSize sizeHint() const override; // 300×150

protected:
    void paintEvent(QPaintEvent* ev) override;

private:
    Theme theme_;
    bool inUse_ = false;
    QPixmap panel_, skull_;
};

// Preferências › Aparência: tema (cartões) e nível dos efeitos visuais.
// "Aplicar" grava no ThemeManager e fecha; "Cancelar" fecha sem mudar nada.
class PreferencesDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PreferencesDialog(ThemeManager* themes, QWidget* parent = nullptr);
    QString selectedTheme() const;
    EffectsLevel selectedLevel() const;

    void accept() override;

private:
    ThemeManager* themes_;
    QButtonGroup* cards_;
    QRadioButton* full_;
    QRadioButton* reduced_;
    QRadioButton* off_;
};
