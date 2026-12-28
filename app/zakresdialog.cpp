#include "zakresdialog.hpp"

#include "helpwindow.hpp"
#include "systemfont.hpp"

#include "exeresources.hpp"
#include "widgets.hpp"

#include <QPainter>

namespace {

// Client 364 x 318 and the recorded places (docs/ui.md#zakres); text places measured on the
// original's screen.
constexpr int kWidth = 364, kHeight = 318;

// The class names beside the boxes, per scope: the new school system and the old one
// (strings in the EXE's data segment, 1130:06c8 to 1130:089f).
const char* const kNames[2][2][5] = {
    {{"Klasa V", "Klasa VI", "Gimnazjum klasa I", "Gimnazjum klasa II", "Powtórka i testy"},
     {"Klasa V", "Klasa VI", "Klasa VII", "Klasa VIII", "Egzamin do liceum"}},
    {{"Gimnazjum klasa III", "Liceum klasa I", "Liceum klasa II", "Liceum klasa III",
      "Matura i egzamin wstępny na studia"},
     {"Liceum klasa I", "Liceum klasa II", "Liceum klasa III", "Liceum klasa IV", ""}},
};

// Text drawn with the top of its capitals at y (Arial 13: capitals are 10 pixels high).
void textAt(QPainter& p, int x, int capTop, const QString& s)
{
    p.drawText(x, capTop + 10, s);
}

} // namespace

ZakresDialog::ZakresDialog(const pit::Scope& scope, const std::array<bool, 10>& installed, const ExeResources& res,
                           QWidget* parent)
    : QDialog(parent), res_(res), scope_(scope), installed_(installed)
{
    ui::useOriginalKeys(this);
    setWindowTitle(QStringLiteral("Zakres"));
    setFixedSize(kWidth, kHeight);
    setFont(ui::font(13));

    picture_ = new ui::BitmapButton(res.bitmap(QStringLiteral("ZKR1")), {}, this);
    picture_->move(80, 10);
    picture_->setTabStop();
    connect(picture_, &QAbstractButton::clicked, this, [this] {
        scope_.scope = scope_.scope == 2 ? 1 : 2;
        refresh();
    });
    for (int k = 0; k < 5; ++k) {
        boxes_[k] = new ui::BitmapButton(res.bitmap(QStringLiteral("D1301")), {}, this);
        boxes_[k]->move(38, 100 + 30 * k);
        boxes_[k]->setTabStop();
        connect(boxes_[k], &QAbstractButton::clicked, this, [this, k] {
            const int i = (scope_.scope == 2 ? 5 : 0) + k;
            scope_.checked[static_cast<std::size_t>(i)] = !scope_.checked[static_cast<std::size_t>(i)];
            refresh();
        });
    }
    auto* ok = new ui::PushButton(QStringLiteral("OK"), this);
    ok->setGeometry(140, 286, 90, 26);
    connect(ok, &QAbstractButton::clicked, this, &QDialog::accept);
    auto* help = new ui::PushButton(QStringLiteral("Pomoc"), this);
    help->setGeometry(245, 286, 90, 26);
    Help::bind(this, help, QStringLiteral("OkZakres"));  // [code 1010:0023, 00b2]
    ok->setFocus();
    refresh();
}

void ZakresDialog::refresh()
{
    // ZKR1 shows the basic scope chosen, ZKR2 the advanced one; D3301 is a ticked box, D1301 an
    // empty one [obs: D3301 matches the original's ticked boxes].
    picture_->setImages(res_.bitmap(scope_.scope == 2 ? QStringLiteral("ZKR2") : QStringLiteral("ZKR1")), {});
    const int first = scope_.scope == 2 ? 5 : 0;
    for (int k = 0; k < 5; ++k) {
        // D5301, disabled, when the level's archive is not in the folder [code 1010:0af2-0b48].
        const auto i = static_cast<std::size_t>(first + k);
        boxes_[k]->setImages(res_.bitmap(!installed_[i]        ? QStringLiteral("D5301")
                                         : scope_.checked[i] ? QStringLiteral("D3301")
                                                             : QStringLiteral("D1301")),
                             {});
        boxes_[k]->setEnabled(installed_[i]);
    }
    update();
}

void ZakresDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), ui::kFace);
    ui::etched(p, QRect(9, 59, 344, 206));
    p.setPen(Qt::black);
    p.drawLine(65, 93, 299, 93);
    // The headings in the DC's own font, the System font [obs: bold, wider than bold Arial; that no
    // font is selected is unconfirmed]: ink from x 67 and 228, capitals' top at 78.
    const SystemFont& sf = SystemFont::instance();
    const auto heading = [&](int inkX, const QString& t) {
        sf.draw(p, inkX - sf.inkLeft(t[0]), 78 - sf.capitalTop(), t, Qt::black);
    };
    heading(67, QStringLiteral("Nowy system"));
    heading(228, QStringLiteral("Stary system"));
    p.setFont(ui::font(13));
    const int s = scope_.scope == 2 ? 1 : 0;
    for (int k = 0; k < 5; ++k) {
        textAt(p, 65, 105 + 30 * k, QString::fromUtf8(kNames[s][0][k]));
        textAt(p, 205, 105 + 30 * k, QString::fromUtf8(kNames[s][1][k]));
    }
}
