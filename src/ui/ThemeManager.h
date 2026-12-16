#pragma once

#include "Theme.h"

#include <QElapsedTimer>
#include <QObject>

#include <memory>
#include <vector>

class QTimer;

// Tema e nível de efeitos do programa: carrega os temas (embutidos e da pasta do usuário), aplica
// folha de estilo, paleta e fonte no app, guarda a escolha em QSettings ("aparencia/tema",
// "aparencia/efeitos") e é o relógio dos efeitos (~30 fps enquanto há o que animar).
class ThemeManager : public QObject
{
    Q_OBJECT
public:
    // Registra as fontes, carrega os temas e aplica o tema salvo (Cripta se não existir mais).
    // defaultLevel: nível dos efeitos sem preferência salva (o Android começa em Reduzidos).
    explicit ThemeManager(QObject* parent = nullptr, const QString& userDir = defaultUserDir(),
                          EffectsLevel defaultLevel = EffectsLevel::Full);
    ~ThemeManager() override;

    static QString defaultUserDir(); // AppLocalDataLocation + "/temas"

    QList<const Theme*> themes() const; // cripta, grimorio, depois os do usuário por nome
    const Theme& current() const;
    bool setTheme(const QString& id);   // aplica e salva; false (sem mudar nada) se não existe

    EffectsLevel effectsLevel() const { return level_; }
    void setEffectsLevel(EffectsLevel level); // salva

    void setPaused(bool paused); // janela minimizada ou escondida
    bool clockRunning() const;   // nível ≠ Desligados e não pausado

    QStringList loadErrors() const { return loadErrors_; } // "<pasta>: <erro>" de cada tema recusado

signals:
    void themeChanged(const Theme& theme);
    void effectsLevelChanged(EffectsLevel level);
    void tick(double seconds); // a cada 33 ms enquanto o relógio corre; segundos desde a criação

private:
    void loadUserThemes(const QString& dir);
    const Theme* find(const QString& id) const;
    void apply();
    void updateClock();

    std::vector<std::unique_ptr<Theme>> themes_;
    const Theme* current_ = nullptr;
    EffectsLevel level_ = EffectsLevel::Full;
    bool paused_ = false;
    QStringList loadErrors_;
    QTimer* clock_ = nullptr;
    QElapsedTimer elapsed_;
};
