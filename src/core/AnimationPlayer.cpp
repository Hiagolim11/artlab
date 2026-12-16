#include "AnimationPlayer.h"

#include "Playback.h"

#include <algorithm>

AnimationPlayer::AnimationPlayer(QObject* parent)
    : QObject(parent)
{
    elapsed_.start();
    clock = [this] { return elapsed_.elapsed(); };
    timer_.setInterval(15);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &AnimationPlayer::tick);
}

void AnimationPlayer::restartAtCurrentFrame()
{
    start_ = clock() - frameStartMs(durations_, frame_);
}

void AnimationPlayer::setDurations(const QList<int>& durations)
{
    durations_ = durations;
    const int clamped = std::clamp(frame_, 0, std::max(int(durations_.size()) - 1, 0));
    const bool changed = clamped != frame_;
    frame_ = clamped;
    if (playing_)
        restartAtCurrentFrame();
    if (changed)
        emit frameChanged(frame_);
}

void AnimationPlayer::play()
{
    if (playing_)
        return;
    playing_ = true;
    restartAtCurrentFrame();
    timer_.start();
    emit playingChanged(true);
}

void AnimationPlayer::pause()
{
    if (!playing_)
        return;
    playing_ = false;
    timer_.stop();
    emit playingChanged(false);
}

void AnimationPlayer::toggle()
{
    playing_ ? pause() : play();
}

void AnimationPlayer::setFrame(int frame)
{
    frame = std::clamp(frame, 0, std::max(int(durations_.size()) - 1, 0));
    const bool changed = frame != frame_;
    frame_ = frame;
    if (playing_)
        restartAtCurrentFrame();
    if (changed)
        emit frameChanged(frame_);
}

void AnimationPlayer::tick()
{
    if (!playing_ || durations_.isEmpty())
        return;
    const qint64 elapsed = clock() - start_;
    const bool ended = !loop_ && elapsed >= frameStartMs(durations_, int(durations_.size()));
    const int f = frameAtMs(durations_, elapsed, loop_);
    if (f != frame_) {
        frame_ = f;
        emit frameChanged(frame_);
    }
    if (ended)
        pause();
}
