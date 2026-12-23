#include "pomocnik.hpp"

#include "exeresources.hpp"
#include "sounds.hpp"

#include <QCloseEvent>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QPainter>
#include <QScreen>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

// The form resource TFORM1 of HELP.BIN: client 133 x 161, white; the animation at 8,0; a timer
// of 150 ms [data].
constexpr QSize kClient(133, 161);
constexpr QPoint kAnimation(8, 0);
constexpr int kTickMs = 150;

// The window's fixed size. The original's 133 pixels leave no room for the caption beside the
// buttons of today's title bars, whose width a program cannot ask for: about four buttons' worth,
// each as wide as the title bar is high, is kept free.
QSize windowSize(const QString& title)
{
    const QFontMetrics fm(QFontDatabase::systemFont(QFontDatabase::TitleFont));
    const int button = std::max(32, fm.height() * 2);
    return {std::max(kClient.width(), fm.horizontalAdvance(title) + 4 * button), kClient.height()};
}

// The animations, numbered as in HELP.BIN's table (1 = z-a … 7 = z-z) [data 0x42d8ac].
const char* const kClips[] = {"", "z-a", "z-d", "z-g", "z-n", "z-s", "z-w", "z-z"};

struct Remark {
    int number;
    int clip;
    int kom;
    int length;  // of the remark's text, which only sets how long it lasts (docs/media.md)
};

// HELP.BIN's message 0x464 handler (0x42c318): animation, voice and text for each remark number;
// the texts are in docs/media.md [code; data: string table].
constexpr Remark kRemarks[] = {
    {10, 1, 3, 48},  {11, 2, 2, 45},  {12, 4, 1, 15},  {14, 3, 4, 54},  {16, 4, 10, 14}, {17, 1, 9, 21},
    {20, 3, 13, 17}, {21, 1, 5, 28},  {22, 4, 7, 40},  {23, 2, 6, 45},  {24, 3, 8, 39},  {25, 4, 11, 32},
    {26, 1, 12, 44}, {27, 5, 14, 19}, {28, 6, 15, 14}, {29, 3, 16, 68}, {30, 4, 17, 11}, {31, 3, 18, 62},
};

}  // namespace

Pomocnik::Pomocnik(const QString& folder, bool silent, QWidget* parent)
    : QWidget(parent, Qt::Tool | Qt::WindowStaysOnTopHint), folder_(folder)
{
    // The caption has a trailing space, as the original's form [data].
    setWindowTitle(QStringLiteral("Pomocnik "));
    setFixedSize(windowSize(windowTitle()));
    setAttribute(Qt::WA_DeleteOnClose);
    voice_ = new SoundChannel(this);
    tick_ = new QTimer(this);
    connect(tick_, &QTimer::timeout, this, &Pomocnik::tick);
    tick_->start(kTickMs);
    frames_ = new QTimer(this);
    connect(frames_, &QTimer::timeout, this, [this] {
        // One repetition: the last frame stays [unconfirmed].
        if (frame_ + 1 < static_cast<int>(clip_.frames.size())) {
            ++frame_;
            update();
        } else {
            frames_->stop();
        }
    });
    // FormCreate (0x42c8d8): 40 pixels from the screen's right edge, 30 from the top; the greeting
    // with kom_14, and 15 ticks before the next remark is taken.
    const QScreen* screen = QGuiApplication::primaryScreen();
    const QRect s = screen ? screen->geometry() : QRect(0, 0, 1024, 768);
    // The frame is not known before the window is shown; a tool window's is 8 wide and 36 high
    // on the original's screen (149 x 197 for the 133 x 161 client) [obs: window tree].
    move(s.right() + 1 - (width() + 16) - 40, 30);
    play(QString::fromLatin1(kClips[5]));
    if (!silent) voice(14);
    counter_ = 15;
}

Pomocnik::~Pomocnik() = default;

void Pomocnik::remark(int number, bool silent)
{
    const bool trace = qEnvironmentVariableIntValue("PIT_TRACE_SOUND") != 0;
    if (counter_ > 0) {  // still speaking: dropped
        if (trace) std::fprintf(stderr, "pomocnik: %d dropped (busy)\n", number);
        return;
    }
    if (number == last_) {  // the same remark again: dropped, and forgotten
        if (trace) std::fprintf(stderr, "pomocnik: %d dropped (repeat)\n", number);
        last_ = 0;
        return;
    }
    const auto it = std::find_if(std::begin(kRemarks), std::end(kRemarks), [number](const Remark& r) { return r.number == number; });
    if (it == std::end(kRemarks)) return;  // Pitagoras sends no other numbers
    raise();
    last_ = number;
    // Round(len × 0.5 + 10 / len) ticks, at least 7; x87 rounding, ties to even.
    counter_ = std::max(7, static_cast<int>(std::nearbyint(it->length * 0.5 + 10.0 / it->length)));
    play(QString::fromLatin1(kClips[it->clip]));
    if (!silent) voice(it->kom);
}

void Pomocnik::stopVoice()
{
    voice_->stop();
}

void Pomocnik::tick()
{
    // Timer1Timer (0x42c820): when the counter runs out, the standing animation once.
    if (counter_ > 0 && --counter_ == 0) play(QString::fromLatin1(kClips[7]));
}

void Pomocnik::play(const QString& clip)
{
    clipName_ = clip;
    clip_ = readAvi(findDataFile(folder_, clip + QStringLiteral(".dat")));
    frame_ = 0;
    update();
    frames_->start(clip_.frameMs);
}

void Pomocnik::voice(int kom)
{
    voice_->play(findDataFile(folder_, QStringLiteral("kom_%1.snf").arg(kom, 2, 10, QLatin1Char('0'))));
}

void Pomocnik::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    // The original's client area, centred in the wider window.
    const QPoint origin((width() - kClient.width()) / 2, 0);
    if (frame_ < static_cast<int>(clip_.frames.size()))
        p.drawImage(origin + kAnimation, clip_.frames[static_cast<std::size_t>(frame_)]);
}

void Pomocnik::closeEvent(QCloseEvent* e)
{
    // FormClose (0x42cad8) only stops the sound [code]; the port also tells the main window, which
    // unticks Opcje → Pomocnik (docs/media.md#the-port).
    stopVoice();
    e->accept();
    if (closed) closed();
}
