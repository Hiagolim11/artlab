#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>

#include <functional>

// Toca os quadros pelas durações. O tempo vem de `clock` (ms), que os testes podem trocar;
// um timer interno chama tick() a cada 15 ms enquanto toca.
class AnimationPlayer : public QObject
{
    Q_OBJECT
public:
    explicit AnimationPlayer(QObject* parent = nullptr);

    // Mantém o quadro atual se ainda existir, senão limita (e avisa).
    void setDurations(const QList<int>& durations);
    const QList<int>& durations() const { return durations_; }
    void setLoop(bool on) { loop_ = on; }
    bool loop() const { return loop_; }

    void play();
    void pause();
    void toggle();
    bool isPlaying() const { return playing_; }

    // Tocando, recomeça a contagem a partir deste quadro.
    void setFrame(int frame);
    int frame() const { return frame_; }

    void tick();

    std::function<qint64()> clock;

signals:
    void frameChanged(int frame);
    void playingChanged(bool playing);

private:
    void restartAtCurrentFrame();

    QList<int> durations_;
    bool loop_ = true;
    bool playing_ = false;
    int frame_ = 0;
    qint64 start_ = 0;
    QTimer timer_;
    QElapsedTimer elapsed_;
};
