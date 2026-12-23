#include "sounds.hpp"

#include <cstdio>

#ifdef PIT_HAVE_MULTIMEDIA
#include <QSoundEffect>
#include <QUrl>
#endif

struct SoundChannel::Impl {
#ifdef PIT_HAVE_MULTIMEDIA
    std::unique_ptr<QSoundEffect> effect;
#endif
};

SoundChannel::SoundChannel(QObject* parent) : QObject(parent), impl_(std::make_unique<Impl>()) {}

SoundChannel::~SoundChannel() = default;

void SoundChannel::play(const QString& path)
{
    stop();
    last_ = path;
    // PIT_TRACE_SOUND=1 prints every sound started, for checking a run without audio.
    if (qEnvironmentVariableIntValue("PIT_TRACE_SOUND"))
        std::fprintf(stderr, "sound: %s\n", qPrintable(path));
#ifdef PIT_HAVE_MULTIMEDIA
    // A new effect per sound: QSoundEffect loads asynchronously and plays once loaded.
    impl_->effect = std::make_unique<QSoundEffect>();
    impl_->effect->setSource(QUrl::fromLocalFile(path));
    impl_->effect->play();
#endif
}

void SoundChannel::stop()
{
#ifdef PIT_HAVE_MULTIMEDIA
    if (impl_->effect) impl_->effect->stop();
    impl_->effect.reset();
#endif
}
