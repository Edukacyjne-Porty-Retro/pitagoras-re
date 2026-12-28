#include "chooserdialog.hpp"

#include "helpwindow.hpp"
#include "pagelayout.hpp"
#include "pagepainter.hpp"
#include "session.hpp"
#include "widgets.hpp"

#include "pit/markup.hpp"

#include <QFontMetrics>
#include <QListWidget>
#include <QPainter>
#include <QRandomGenerator>
#include <QStyledItemDelegate>

namespace {

// Client 524 x 320 and the recorded places (docs/ui.md#the-chooser-lista-zadań).
constexpr int kWidth = 524, kHeight = 320;
const QRect kList(12, 35, 150, 162);
const QRect kPreview(175, 35, 335, 191);
const QRect kBar(190, 267, 302, 20);
// The first text line of the preview: its line box starts 15 pixels into the preview
// [obs: capitals of the first line 21 pixels below the preview's top].
constexpr int kPreviewTop = 15;

// List box items as the original's: 16 pixels high, text 1 pixel from the left with its capitals
// 3 pixels below the item's top, the selection in blue with a dotted focus rectangle [obs].
class ItemDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {0, 16}; }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& index) const override
    {
        const bool selected = opt.state & QStyle::State_Selected;
        p->fillRect(opt.rect, selected ? ui::kSelection : ui::kWhite);
        p->setFont(ui::font(13));
        p->setPen(selected ? Qt::white : Qt::black);
        p->drawText(opt.rect.left() + 1, opt.rect.top() + 3 + 10, index.data().toString());
        if (selected) {
            // The focus rectangle: every other pixel of the item's edge inverted (DrawFocusRect).
            const QRect r = opt.rect;
            p->setPen(QColor(255 - 48, 255 - 150, 255 - 250));
            for (int x = r.left(); x <= r.right(); ++x)
                for (int y : {r.top(), r.bottom()})
                    if ((x + y) % 2) p->drawPoint(x, y);
            for (int y = r.top() + 1; y < r.bottom(); ++y)
                for (int x : {r.left(), r.right()})
                    if ((x + y) % 2) p->drawPoint(x, y);
        }
    }
};

} // namespace

ChooserDialog::ChooserDialog(Session& session, const QString& topic, const pit::Line& ids, bool examples,
                             QWidget* parent)
    : QDialog(parent), session_(session), topic_(topic), examples_(examples)
{
    ui::useOriginalKeys(this);
    // "Lista przykładów" for examples [obs: work/m6x/b1.tree].
    setWindowTitle(examples ? QString::fromUtf8("Lista przykładów") : QString::fromUtf8("Lista zadań"));
    setFixedSize(kWidth, kHeight);
    setFont(ui::font(13));
    fonts_ = std::make_unique<PageFonts>(session.folder());
    entries_ = pit::chooser_entries(session.data(), session.levels(), ids, examples);

    list_ = new QListWidget(this);
    list_->setGeometry(kList);
    list_->setFont(ui::font(13));
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setStyleSheet(QStringLiteral("QListWidget { border: 1px solid rgb(158,158,158); background: white; "
                                        "padding: 0px; outline: none; }"));
    list_->setItemDelegate(new ItemDelegate(list_));
    // "Zadanie N (level)" or "Przykład N (level)" (1020:2d33); the word is W_EXER of PIT.WRD.
    const QString word = examples ? QStringLiteral("Przykład") : session.word("W_EXER");
    int n = 0;
    for (const auto& e : entries_)
        list_->addItem(QStringLiteral("%1 %2 (%3)").arg(word).arg(++n).arg(text(e.level)));
    connect(list_, &QListWidget::currentRowChanged, this, &ChooserDialog::preview);
    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (announced_) remarkFor(row);
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
    // Return in the list sends the window 0x52c, OK (1020:0099) [obs: docs/re-notes.md].
    ui::onReturn(list_, [this] { accept(); });

    struct B {
        const char* text;
        int y;
    };
    const B buttons[] = {{"OK", 225}, {"Anuluj", 255}, {"Pomoc", 285}};
    for (const B& b : buttons) {
        auto* w = new ui::PushButton(QString::fromUtf8(b.text), this);
        w->setGeometry(40, b.y, 93, 25);
        if (b.y == 225) connect(w, &QAbstractButton::clicked, this, &QDialog::accept);
        if (b.y == 255) connect(w, &QAbstractButton::clicked, this, &QDialog::reject);
        // PrzykWyb for Przykłady, ZakZad for the exercises [code 1020:0032-01a5].
        if (b.y == 285) Help::bind(this, w, examples ? QStringLiteral("PrzykWyb") : QStringLiteral("ZakZad"));
    }
    if (!entries_.empty()) list_->setCurrentRow(0);
    list_->setFocus();
}

ChooserDialog::~ChooserDialog() = default;

const pit::ChooserEntry* ChooserDialog::chosen() const
{
    const int row = list_->currentRow();
    return row >= 0 && row < static_cast<int>(entries_.size()) ? &entries_[static_cast<std::size_t>(row)] : nullptr;
}

void ChooserDialog::announce()
{
    announced_ = true;
    // Przykłady: remark 31 when the list is filled (1020:2ff1); Zadania: the selected file's.
    if (examples_) {
        if (remark) remark(31);
    } else {
        remarkFor(list_->currentRow());
    }
}

void ChooserDialog::comeBack()
{
    preview(list_->currentRow());
    const QPoint at = pos();
    show();
    move(at);
    raise();
    activateWindow();
    list_->setFocus();
}

void ChooserDialog::remarkFor(int row)
{
    // 1020:0291, only for the exercises' list: the previous result below 60 % gives 21, below 90 %
    // 23, else 22; no previous result 24.
    if (examples_ || !remark || row < 0 || row >= static_cast<int>(entries_.size())) return;
    const pit::ResultRecord* prev = previous ? previous(entries_[static_cast<std::size_t>(row)]) : nullptr;
    if (!prev)
        remark(24);
    else
        remark(prev->percent < 60 ? 21 : prev->percent < 90 ? 23 : 22);
}

void ChooserDialog::selectRow(int row)
{
    if (row >= 0 && row < list_->count()) list_->setCurrentRow(row);
}

void ChooserDialog::setPreviewIndex(int index)
{
    previewIndex_ = index;
    preview(list_->currentRow());
}

void ChooserDialog::preview(int row)
{
    preview_ = QImage();
    if (row >= 0 && row < static_cast<int>(entries_.size())) {
        const pit::ChooserEntry& e = entries_[static_cast<std::size_t>(row)];
        try {
            const pit::ExerciseFile f = pit::parse_exf(session_.data().records(e.archive, e.member));
            std::vector<const pit::Exercise*> loaded;
            for (const auto& ex : f.exercises)
                if (ex && ex->text) loaded.push_back(&*ex);
            if (!loaded.empty()) {
                // One of the file's exercises, at random: the original's preview and the exercise it
                // then opens are drawn separately (docs/re-notes.md).
                const std::size_t pick = previewIndex_ >= 0 && previewIndex_ < static_cast<int>(loaded.size())
                                             ? static_cast<std::size_t>(previewIndex_)
                                             : QRandomGenerator::global()->bounded(static_cast<quint32>(loaded.size()));
                std::vector<pit::DrawOp> ops;
                pit::Rgb color;
                layoutBlock(*loaded[pick]->text, kPreviewTop, *fonts_, ops, color, pit::PictureAdvance::Window, 10,
                            kPreview.width());
                preview_ = QImage(kPreview.size(), QImage::Format_RGB32);
                preview_.fill(ui::kFace);
                QPainter p(&preview_);
                paintOps(p, *fonts_, ops);
            }
        } catch (const pit::FormatError&) {
        }
    }
    update();
}

void ChooserDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), ui::kFace);
    // The topic's name in white on red, in a sunken box 24 pixels wider than the text.
    p.setFont(ui::font(13));
    const int w = QFontMetrics(p.font()).horizontalAdvance(topic_);
    const QRect title(10, 10, w + 24, 15);
    ui::sunken(p, title);
    p.fillRect(title, QColor(255, 0, 0));
    p.setPen(Qt::white);
    p.drawText(title.left() + 12, 13 + 10, topic_);

    ui::sunken(p, kList);
    ui::etched(p, QRect(173, 33, 337, 193));
    // The two lower panels run past the client's bottom [obs].
    ui::etched(p, QRect(173, 242, 338, 200));
    ui::etched(p, QRect(11, 212, 151, 200));
    if (!preview_.isNull()) p.drawImage(kPreview.topLeft(), preview_);

    p.setPen(Qt::black);
    p.drawText(185, 250 + 10, QStringLiteral("Poprzedni wynik:"));
    // The newest record of the selected file, with its date and time at (380, 298) (1020:0fe5).
    const int row = list_->currentRow();
    const pit::ResultRecord* prev =
        previous && row >= 0 && row < static_cast<int>(entries_.size()) ? previous(entries_[static_cast<std::size_t>(row)]) : nullptr;
    ui::drawResultBar(p, kBar, prev ? prev->percent : 0);
    if (prev) {
        p.setPen(Qt::black);
        p.setFont(ui::font(13));
        p.drawText(380, 298 + 3 + 10, QString::fromStdString(pit::result_date_time(*prev)));
    }
}
