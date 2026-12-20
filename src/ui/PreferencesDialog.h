#pragma once

#include "Theme.h"

#include <QAbstractButton>
#include <QDialog>
#include <QPixmap>

class ApiKeyStore;
class PixelLabClient;
class QButtonGroup;
class QCheckBox;
class QLabel;
class QLineEdit;
class QRadioButton;
class QTabWidget;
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

// Preferências, em abas. Aparência: tema (cartões), nível dos efeitos visuais e interface (Clássica ou Toque,
// vale ao abrir de novo; "Desenhar só com a caneta"). IA (só com setAiServices): a chave do PixelLab de quem usa.
// "Aplicar" grava no ThemeManager, em QSettings e no cofre da chave e fecha; "Cancelar" fecha sem mudar nada
// (só "Esquecer chave" apaga na hora).
class PreferencesDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PreferencesDialog(ThemeManager* themes, QWidget* parent = nullptr);
    QString selectedTheme() const;
    EffectsLevel selectedLevel() const;

    // Cria a aba IA. Testar usa um cliente do próprio diálogo, com o mesmo endereço base de `client`.
    void setAiServices(ApiKeyStore* keys, PixelLabClient* client);
    void showAiTab();

    void accept() override;

private:
    void refreshAiStatus();

    QTabWidget* tabs_ = nullptr;
    QWidget* aiPage_ = nullptr;
    ApiKeyStore* keys_ = nullptr;
    PixelLabClient* testClient_ = nullptr;
    QLineEdit* aiKey_ = nullptr;
    QString shownKey_; // a chave que o campo mostrava por último (vinda do cofre)
    QLabel* aiStatus_ = nullptr;
    ThemeManager* themes_;
    QButtonGroup* cards_;
    QRadioButton* full_;
    QRadioButton* reduced_;
    QRadioButton* off_;
    QRadioButton* uiClassic_;
    QRadioButton* uiTouch_;
    QCheckBox* penOnly_;
};
