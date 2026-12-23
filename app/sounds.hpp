#pragma once

// One sound at a time, like `sndPlaySound` with SND_ASYNC: a new sound stops the one playing
// (docs/media.md). Built on Qt Multimedia when it is available; otherwise silent.

#include <QObject>
#include <QString>

#include <memory>

class SoundChannel : public QObject {
public:
    explicit SoundChannel(QObject* parent = nullptr);
    ~SoundChannel() override;

    void play(const QString& path);
    void stop();
    // The file asked for last, for checking without audio.
    const QString& last() const { return last_; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    QString last_;
};
