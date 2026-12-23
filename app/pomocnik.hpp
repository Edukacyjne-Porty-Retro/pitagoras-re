#pragma once

// The Pomocnik: in the original a separate program (HELP.BIN) that Pitagoras sends remark numbers;
// here a window of the program with the same table, timer and drop rules (docs/media.md#the-pomocnik).

#include "avi.hpp"

#include <QString>
#include <QWidget>

class QTimer;
class SoundChannel;

class Pomocnik : public QWidget {
public:
    explicit Pomocnik(const QString& folder, QWidget* parent = nullptr);
    ~Pomocnik() override;

    // Message 0x464: remark `number`; `silent` is the original's lParam (sound off).
    void remark(int number, bool silent);
    // Message 0x465 and FormClose: stop the voice.
    void stopVoice();
    // The animation's frame shown now (for --screen pomocnik).
    int frame() const { return frame_; }
    const QString& clipName() const { return clipName_; }

protected:
    void paintEvent(QPaintEvent*) override;
    void closeEvent(QCloseEvent*) override;

private:
    void play(const QString& clip);
    void voice(int kom);
    void tick();

    QString folder_;
    SoundChannel* voice_;
    QTimer* tick_;
    QTimer* frames_;
    AviClip clip_;
    QString clipName_;
    int frame_ = 0;
    int counter_ = 0;
    int last_ = 0;
};
