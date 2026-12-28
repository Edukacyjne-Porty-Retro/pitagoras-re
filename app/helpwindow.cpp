#include "helpwindow.hpp"

#include "exeresources.hpp"

#include <QApplication>
#include <QFile>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QStyle>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace {

// Paragraph measures are in half points (1/144 inch) [data: tab stops every 71 = 1.25 cm]; at 96
// pixels per inch, two thirds of a pixel each.
int px(long long halfPoints)
{
    return static_cast<int>((halfPoints * 2 + (halfPoints >= 0 ? 1 : -1)) / 3);
}

constexpr int kMargin = 4;              // left and right of the text
constexpr int kTop = 2;
const QColor kHot(0, 128, 0);           // WinHelp's jump colour, underlined

QString str(const pit::Bytes& b)
{
    return fromCp1250(b);
}

}  // namespace

// --- HelpDocument -------------------------------------------------------------------------------

HelpDocument::HelpDocument(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw std::runtime_error("cannot open " + path.toStdString());
    const QByteArray bytes = f.readAll();
    data_.assign(bytes.begin(), bytes.end());
    file_ = pit::parse_help({data_.data(), data_.size()});
    if (!file_.error.empty() && file_.links.empty())
        throw std::runtime_error(file_.error);

    // Topics in the order of the file; the titles' offsets, sorted, belong to them in the same order.
    std::vector<std::pair<std::uint32_t, pit::Bytes>> titles = file_.titles;
    std::sort(titles.begin(), titles.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    const pit::HelpLink* header = nullptr;
    for (const pit::HelpLink& l : file_.links) {
        if (l.type == 2) {
            Topic t;
            t.title = str(l.title);
            const std::size_t k = topics_.size();
            t.offset = k < titles.size() ? titles[k].first : 0;
            t.back = l.back;
            t.forward = l.forward;
            topics_.push_back(std::move(t));
            header = &l;
            continue;
        }
        if (topics_.empty() || (l.type != 0x20 && l.type != 0x23))
            continue;
        // The non-scrolling region runs from its start to the scrolling region's start.
        const bool fixed = header && header->nonscroll != 0xFFFFFFFFu
                           && (header->scroll == 0xFFFFFFFFu || l.pos < static_cast<long long>(header->scroll));
        (fixed ? topics_.back().fixed : topics_.back().scrolling).push_back(&l);
    }

    // The window "main" (|SYSTEM record 6): place in 1/1024 of the screen, colours.
    for (const auto& r : file_.records) {
        if (r.type != 6 || r.data.size() < 90)
            continue;
        const auto& d = r.data;
        auto i16 = [&](std::size_t p) { return static_cast<std::int16_t>(d[p] | (d[p + 1] << 8)); };
        const unsigned flags = d[0] | (d[1] << 8);
        caption_ = fromCp1250(pit::Bytes(d.begin() + 21, std::find(d.begin() + 21, d.begin() + 72, std::uint8_t{0})));
        if ((flags & 0x78) == 0x78)
            place_ = QRect(i16(72), i16(74), i16(76), i16(78));
        if (flags & 0x100)
            background_ = QColor(d[82], d[83], d[84]);
        if (flags & 0x200)
            fixedBackground_ = QColor(d[86], d[87], d[88]);
        break;
    }
    if (caption_.isEmpty())
        for (const auto& r : file_.records)
            if (r.type == 1)
                caption_ = fromCp1250(pit::Bytes(r.data.begin(), std::find(r.data.begin(), r.data.end(), std::uint8_t{0})));
}

int HelpDocument::topicAt(std::uint32_t offset) const
{
    int best = -1;
    for (std::size_t k = 0; k < topics_.size(); ++k)
        if (topics_[k].offset <= offset && (best < 0 || topics_[k].offset >= topics_[static_cast<std::size_t>(best)].offset))
            best = static_cast<int>(k);
    return best;
}

int HelpDocument::topicOf(const QString& context) const
{
    return topicOfHash(pit::help_hash(context.toStdString()));
}

int HelpDocument::topicOfHash(std::int32_t h) const
{
    for (const auto& [hash, offset] : file_.contexts)
        if (hash == h)
            return topicAt(offset);
    return -1;
}

int HelpDocument::jumpTarget(std::uint8_t kind, std::uint32_t value) const
{
    if (kind == 0xE0 || kind == 0xE1)
        return topicAt(value);
    return topicOfHash(static_cast<std::int32_t>(value));
}

QImage HelpDocument::picture(int number) const
{
    const auto it = pictures_.find(number);
    if (it != pictures_.end())
        return it->second;
    QImage img;
    if (const pit::HelpPicture* p = file_.picture(number); p && (p->type == 5 || p->type == 6)) {
        const int w = static_cast<int>(p->width), h = static_cast<int>(p->height), bits = static_cast<int>(p->bits);
        const std::size_t stride = (static_cast<std::size_t>(w) * bits + 31) / 32 * 4;
        if (w > 0 && h > 0 && w < 4096 && h < 4096 && (bits == 1 || bits == 4 || bits == 8 || bits == 24)
            && p->pixels.size() >= stride * static_cast<std::size_t>(h)) {
            img = QImage(w, h, QImage::Format_RGB32);
            auto colour = [&](std::size_t i) {
                const std::size_t o = 4 * i;
                return o + 2 < p->palette.size() ? qRgb(p->palette[o + 2], p->palette[o + 1], p->palette[o]) : qRgb(0, 0, 0);
            };
            for (int y = 0; y < h; ++y) {
                const std::uint8_t* row = p->pixels.data() + stride * static_cast<std::size_t>(h - 1 - y);  // bottom-up
                auto* out = reinterpret_cast<QRgb*>(img.scanLine(y));
                for (int x = 0; x < w; ++x) {
                    if (bits == 24)
                        out[x] = qRgb(row[3 * x + 2], row[3 * x + 1], row[3 * x]);
                    else if (bits == 8)
                        out[x] = colour(row[x]);
                    else if (bits == 4)
                        out[x] = colour((row[x / 2] >> (x % 2 ? 0 : 4)) & 15);
                    else
                        out[x] = colour((row[x / 8] >> (7 - x % 8)) & 1);
                }
            }
        }
    }
    pictures_[number] = img;
    return img;
}

// --- HelpPage -----------------------------------------------------------------------------------

HelpPage::HelpPage(const HelpDocument& doc, QWidget* parent) : QWidget(parent), doc_(doc)
{
    setMouseTracking(true);
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Fixed);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
}

void HelpPage::setLinks(std::vector<const pit::HelpLink*> links, QColor background)
{
    links_ = std::move(links);
    background_ = background;
    boxes_.clear();
    hots_.clear();
    layout(width(), &boxes_, &hots_);
    updateGeometry();
    update();
}

namespace {

QFont fontOf(const pit::HelpFile& f, int index)
{
    QFont font(QStringLiteral("Arial"));
    font.setPointSizeF(10);
    if (index >= 0 && index < static_cast<int>(f.fonts.size())) {
        const pit::HelpFontDescriptor& d = f.fonts[static_cast<std::size_t>(index)];
        if (d.face < f.faces.size())
            font.setFamily(fromCp1250(f.faces[d.face]));
        font.setPointSizeF(d.half_points / 2.0);
        font.setBold(d.attributes & 0x01);
        font.setItalic(d.attributes & 0x02);
        font.setUnderline(d.attributes & 0x04);
        font.setStrikeOut(d.attributes & 0x08);
    }
    return font;
}

QColor colourOf(const pit::HelpFile& f, int index)
{
    if (index >= 0 && index < static_cast<int>(f.fonts.size())) {
        const auto& c = f.fonts[static_cast<std::size_t>(index)].fg;
        return QColor(c[0], c[1], c[2]);
    }
    return Qt::black;
}

}  // namespace

int HelpPage::layout(int width, std::vector<Box>* boxes, std::vector<Hot>* hots) const
{
    using K = pit::HelpItem::Kind;
    const pit::HelpFile& f = doc_.file();
    int y = links_.empty() ? 0 : kTop;
    int font = 0;
    bool hot = false;
    int hotTopic = -1;
    pit::HelpParagraph par;
    bool parStart = true, firstLine = true;
    std::vector<QRect> floats;  // left-floating pictures (bml)
    std::vector<Box> line;
    int x = 0;

    auto metrics = [&](int fi) { return QFontMetrics(fontOf(f, fi)); };
    auto leftAt = [&](int top, int height) {
        int left = kMargin + px(par.left) + (firstLine ? px(par.first) : 0);
        for (const QRect& r : floats)
            if (r.top() < top + height && r.bottom() >= top)
                left = std::max(left, r.right() + 1 + 4);
        return left;
    };
    auto right = [&] { return width - kMargin - px(par.right); };
    auto beginLine = [&] {
        if (parStart) {
            y += px(par.above);
            parStart = false;
        }
        x = leftAt(y, metrics(font).height());
    };
    auto flush = [&] {
        int ascent = 0, descent = 0;
        if (line.empty()) {
            const QFontMetrics fm = metrics(font);
            ascent = fm.ascent();
            descent = fm.descent();
        }
        for (const Box& b : line) {
            if (b.font < 0) {
                ascent = std::max(ascent, b.rect.height());
            } else {
                const QFontMetrics fm = metrics(b.font);
                ascent = std::max(ascent, fm.ascent());
                descent = std::max(descent, fm.descent());
            }
        }
        int shift = 0;
        if (!line.empty() && (par.bits & 0x0C00)) {
            const int used = line.back().rect.right() + 1;
            const int room = right() - used;
            shift = (par.bits & 0x0400) ? room : room / 2;
        }
        for (Box b : line) {
            b.baseline = y + ascent;
            b.rect.moveLeft(b.rect.left() + std::max(0, shift));
            b.rect.moveTop(b.font < 0 ? y + ascent - b.rect.height() : y);
            if (b.font >= 0)
                b.rect.setHeight(ascent + descent);
            if (hots && b.hot)
                hots->push_back({b.rect, b.target});
            if (boxes)
                boxes->push_back(b);
        }
        y += ascent + descent;
        line.clear();
        firstLine = false;
    };
    auto add = [&](Box b, int w) {
        if (line.empty() && x == 0)
            beginLine();
        if (!line.empty() && x + w > right()) {
            flush();
            beginLine();
        }
        b.rect = QRect(x, 0, w, b.rect.height());
        x += w;
        line.push_back(std::move(b));
    };
    auto word = [&](const QString& s) {
        const QFontMetrics fm = metrics(font);
        Box b;
        b.text = s;
        b.font = font;
        b.hot = hot;
        b.target = hotTopic;
        b.rect.setHeight(fm.height());
        add(std::move(b), fm.horizontalAdvance(s));
    };
    auto endParagraph = [&] {
        if (line.empty() && x == 0)
            beginLine();
        flush();
        y += px(par.below);
        parStart = true;
        firstLine = true;
        x = 0;
    };

    for (const pit::HelpLink* link : links_) {
        for (const pit::HelpItem& it : link->items) {
            switch (it.kind) {
            case K::Paragraph:
                if (!line.empty())
                    endParagraph();
                par = it.paragraph;
                parStart = true;
                firstLine = true;
                x = 0;
                break;
            case K::Text: {
                // Words with their trailing spaces, so that a line breaks between them.
                const QString s = str(it.text);
                int start = 0;
                for (int i = 0; i < s.size(); ++i)
                    if (s[i] == QLatin1Char(' ') && (i + 1 == s.size() || s[i + 1] != QLatin1Char(' '))) {
                        word(s.mid(start, i + 1 - start));
                        start = i + 1;
                    }
                if (start < s.size())
                    word(s.mid(start));
                break;
            }
            case K::Font: font = static_cast<int>(it.value); break;
            case K::NbSpace: word(QStringLiteral(" ")); break;
            case K::NbHyphen: word(QStringLiteral("-")); break;
            case K::Tab: {
                if (line.empty() && x == 0)
                    beginLine();
                const int base = kMargin + px(par.left);
                int stop = -1;
                for (const auto& [pos, type] : par.tabs)
                    if (base + px(pos) > x) {
                        stop = base + px(pos);
                        break;
                    }
                if (stop < 0)
                    stop = base + ((x - base) / px(71) + 1) * px(71);
                Box b;
                b.font = font;
                b.rect.setHeight(metrics(font).height());
                add(std::move(b), std::max(0, stop - x));
                break;
            }
            case K::LineBreak:
                if (line.empty() && x == 0)
                    beginLine();
                flush();
                x = leftAt(y, metrics(font).height());
                break;
            case K::ParEnd: endParagraph(); break;
            case K::Jump:
                hot = true;
                hotTopic = doc_.jumpTarget(it.code, it.topic);
                break;
            case K::HotspotEnd: hot = false; break;
            case K::Picture: {
                if (it.body != pit::HelpItem::Body::Reference)
                    break;
                const QImage img = doc_.picture(static_cast<int>(it.value));
                if (img.isNull())
                    break;
                if (it.align == 'c') {  // as a character
                    Box b;
                    b.image = img;
                    b.hot = hot;
                    b.target = hotTopic;
                    b.rect.setHeight(img.height());
                    add(std::move(b), img.width());
                } else {  // at the left or right margin, the text flowing beside it
                    if (line.empty() && x == 0)
                        beginLine();
                    const int top = y;
                    const int left = it.align == 'l' ? kMargin + px(par.left) : right() - img.width();
                    const QRect r(left, top, img.width(), img.height());
                    if (it.align == 'l') {
                        floats.push_back(r);
                        if (line.empty())
                            x = std::max(x, r.right() + 1 + 4);
                    }
                    if (boxes) {
                        Box b;
                        b.image = img;
                        b.rect = r;
                        boxes->push_back(b);
                    }
                }
                break;
            }
            default: break;
            }
        }
    }
    if (!line.empty())
        flush();
    for (const QRect& r : floats)
        y = std::max(y, r.bottom() + 1);
    return links_.empty() ? 0 : y + kTop;
}

std::vector<int> HelpPage::jumps() const
{
    std::vector<Hot> hots;
    layout(std::max(width(), 100), nullptr, &hots);
    std::vector<int> out;
    for (const Hot& h : hots)
        if (out.empty() || out.back() != h.topic)
            out.push_back(h.topic);
    return out;
}

int HelpPage::heightForWidth(int w) const
{
    return layout(w, nullptr, nullptr);
}

void HelpPage::resizeEvent(QResizeEvent*)
{
    boxes_.clear();
    hots_.clear();
    const int h = layout(width(), &boxes_, &hots_);
    if (h != height())
        setFixedHeight(h);
}

void HelpPage::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), background_);
    for (const Box& b : boxes_) {
        if (!b.image.isNull()) {
            p.drawImage(b.rect.topLeft(), b.image);
            continue;
        }
        if (b.text.isEmpty())
            continue;
        QFont font = fontOf(doc_.file(), b.font);
        if (b.hot)
            font.setUnderline(true);
        p.setFont(font);
        p.setPen(b.hot ? kHot : colourOf(doc_.file(), b.font));
        p.drawText(b.rect.left(), b.baseline, b.text);
    }
}

void HelpPage::mouseMoveEvent(QMouseEvent* e)
{
    const bool over = std::any_of(hots_.begin(), hots_.end(), [&](const Hot& h) { return h.topic >= 0 && h.rect.contains(e->pos()); });
    setCursor(over ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void HelpPage::mousePressEvent(QMouseEvent* e)
{
    for (const Hot& h : hots_)
        if (h.rect.contains(e->pos())) {
            emit jump(h.topic);
            return;
        }
}

// --- HelpWindow ---------------------------------------------------------------------------------

HelpWindow::HelpWindow(std::shared_ptr<HelpDocument> doc, QWidget* parent)
    : QWidget(parent, Qt::Window), doc_(std::move(doc))
{
    setWindowTitle(doc_->caption());
    setAttribute(Qt::WA_DeleteOnClose);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto* bar = new QHBoxLayout;
    bar->setContentsMargins(2, 2, 2, 2);
    bar->setSpacing(2);
    auto* contents = new QPushButton(QString::fromUtf8("Spis treści"), this);
    back_ = new QPushButton(QStringLiteral("Wstecz"), this);
    prev_ = new QPushButton(QStringLiteral("<<"), this);
    next_ = new QPushButton(QStringLiteral(">>"), this);
    for (QPushButton* b : {contents, back_, prev_, next_}) {
        b->setFocusPolicy(Qt::NoFocus);
        bar->addWidget(b);
    }
    bar->addStretch(1);
    v->addLayout(bar);
    fixed_ = new HelpPage(*doc_, this);
    v->addWidget(fixed_);
    scroll_ = new QScrollArea(this);
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrolling_ = new HelpPage(*doc_, scroll_);
    scroll_->setWidget(scrolling_);
    QPalette pal = scroll_->viewport()->palette();
    pal.setColor(QPalette::Window, doc_->background());
    scroll_->viewport()->setPalette(pal);
    scroll_->viewport()->setAutoFillBackground(true);
    v->addWidget(scroll_, 1);

    connect(contents, &QPushButton::clicked, this, &HelpWindow::contentsRequested);
    connect(back_, &QPushButton::clicked, this, [this] {
        if (history_.empty())
            return;
        const int t = history_.back();
        history_.pop_back();
        showTopic(t, false);
    });
    connect(prev_, &QPushButton::clicked, this, [this] {
        if (current_ >= 0) showTopic(doc_->topicAt(doc_->topics()[static_cast<std::size_t>(current_)].back));
    });
    connect(next_, &QPushButton::clicked, this, [this] {
        if (current_ >= 0) showTopic(doc_->topicAt(doc_->topics()[static_cast<std::size_t>(current_)].forward));
    });
    for (HelpPage* page : {fixed_, scrolling_})
        connect(page, &HelpPage::jump, this, [this](int topic) { showTopic(topic); });

    // The window "main": its place in 1/1024 of the screen [data: |SYSTEM record 6].
    const QScreen* screen = QGuiApplication::primaryScreen();
    const QRect s = screen ? screen->geometry() : QRect(0, 0, 1024, 768);
    const QRect r = doc_->place();
    setGeometry(s.x() + r.x() * s.width() / 1024, s.y() + r.y() * s.height() / 1024, r.width() * s.width() / 1024,
                r.height() * s.height() / 1024);
}

void HelpWindow::showTopic(int topic, bool record)
{
    if (topic < 0 || topic >= static_cast<int>(doc_->topics().size()) || topic == current_)
        return;
    if (record && current_ >= 0)
        history_.push_back(current_);
    current_ = topic;
    const HelpDocument::Topic& t = doc_->topics()[static_cast<std::size_t>(topic)];
    fixed_->setLinks(t.fixed, doc_->fixedBackground());
    fixed_->setFixedHeight(fixed_->heightForWidth(width()));
    scrolling_->setLinks(t.scrolling, doc_->background());
    scroll_->verticalScrollBar();
    scroll_->ensureVisible(0, 0);
    sync();
}

bool HelpWindow::followJump(int n)
{
    std::vector<int> all = fixed_->jumps();
    const std::vector<int> more = scrolling_->jumps();
    all.insert(all.end(), more.begin(), more.end());
    if (n < 1 || n > static_cast<int>(all.size()))
        return false;
    showTopic(all[static_cast<std::size_t>(n - 1)]);
    return true;
}

void HelpWindow::sync()
{
    back_->setEnabled(!history_.empty());
    const auto& t = doc_->topics()[static_cast<std::size_t>(current_)];
    const int b = doc_->topicAt(t.back), f = doc_->topicAt(t.forward);
    prev_->setEnabled(current_ > 0 && b >= 0 && b != current_);
    next_->setEnabled(f >= 0 && f != current_ && t.forward != 0xFFFFFFFFu);
}

// --- HelpContents -------------------------------------------------------------------------------

HelpContents::HelpContents(const HelpDocument& doc, const QString& cntPath, QWidget* parent)
    : QDialog(parent), doc_(doc)
{
    resize(420, 440);
    auto* v = new QVBoxLayout(this);
    tree_ = new QTreeWidget(this);
    tree_->setHeaderHidden(true);
    tree_->setRootIsDecorated(true);
    v->addWidget(tree_, 1);
    auto* row = new QHBoxLayout;
    row->addStretch(1);
    auto* show = new QPushButton(QString::fromUtf8("Wyświetl"), this);
    auto* cancel = new QPushButton(QStringLiteral("Anuluj"), this);
    show->setDefault(true);
    row->addWidget(show);
    row->addWidget(cancel);
    v->addLayout(row);
    connect(show, &QPushButton::clicked, this, &HelpContents::choose);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(tree_, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) {
        if (item->childCount())
            item->setExpanded(!item->isExpanded());
        else
            choose();
    });

    // Pit.cnt: ":Title", then "level text" (a book) or "level text=context" (a page) [data].
    QString title = doc.caption();
    const QIcon book = style()->standardIcon(QStyle::SP_DirIcon), page = style()->standardIcon(QStyle::SP_FileIcon);
    QFile f(cntPath);
    std::vector<QTreeWidgetItem*> parents;
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray all = f.readAll();
        for (const QByteArray& raw : all.split('\n')) {
            QString l = fromCp1250(pit::Bytes(raw.begin(), raw.end())).trimmed();
            if (l.startsWith(QLatin1String(":Title "))) {
                title = l.mid(7).trimmed();
                continue;
            }
            if (l.isEmpty() || l.startsWith(QLatin1Char(':')) || !l[0].isDigit())
                continue;
            const int space = l.indexOf(QLatin1Char(' '));
            const int level = l.left(space).toInt();
            const QString rest = space < 0 ? QString() : l.mid(space + 1);
            const int eq = rest.indexOf(QLatin1Char('='));
            const QString text = eq < 0 ? rest : rest.left(eq);
            if (level < 1)
                continue;
            parents.resize(static_cast<std::size_t>(level - 1) < parents.size() ? static_cast<std::size_t>(level - 1)
                                                                              : parents.size());
            auto* item = parents.empty() ? new QTreeWidgetItem(tree_) : new QTreeWidgetItem(parents.back());
            item->setText(0, text);
            if (eq < 0) {
                item->setIcon(0, book);
                parents.push_back(item);
            } else {
                item->setIcon(0, page);
                item->setData(0, Qt::UserRole, rest.mid(eq + 1).trimmed());
            }
        }
    }
    setWindowTitle(QString::fromUtf8("Tematy pomocy: ") + title);
    if (tree_->topLevelItemCount())
        tree_->setCurrentItem(tree_->topLevelItem(0));
}

void HelpContents::choose()
{
    QTreeWidgetItem* item = tree_->currentItem();
    if (!item)
        return;
    if (item->childCount()) {  // a book: Wyświetl opens or closes it, as a double click does
        item->setExpanded(!item->isExpanded());
        return;
    }
    const int t = doc_.topicOf(item->data(0, Qt::UserRole).toString());
    if (t >= 0) {
        emit topicChosen(t);
        accept();
    }
}

// --- Help ---------------------------------------------------------------------------------------

namespace Help {

namespace {

QString folder_;
std::shared_ptr<HelpDocument> doc_;
QPointer<HelpWindow> window_;
QPointer<HelpContents> contents_;

bool load()
{
    if (doc_)
        return true;
    const QString path = findDataFile(folder_, QStringLiteral("pit.hlp"));
    try {
        if (path.isEmpty())
            throw std::runtime_error("missing");
        doc_ = std::make_shared<HelpDocument>(path);
    } catch (const std::exception&) {
        QMessageBox::warning(QApplication::activeWindow(), QStringLiteral("Pomoc"),
                             QString::fromUtf8("Nie można otworzyć pliku pomocy PIT.HLP."));
        return false;
    }
    return true;
}

// The original's help is a program of its own (WinHelp), so it works whatever window of Pitagoras is
// open. In the port a modal dialog blocks every other window except its own (transient) children, so
// the help's windows are made children of the newest modal dialog while there is one.
class ModalFollower : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject* o, QEvent* e) override
    {
        // A widget gets Show before its window becomes modal, and Hide once it no longer is.
        if (e->type() == QEvent::Show || e->type() == QEvent::Hide) {
            auto* w = qobject_cast<QWidget*>(o);
            if (w && w->isWindow() && w->isModal())
                follow(e->type() == QEvent::Show ? w->windowHandle() : QGuiApplication::modalWindow());
        }
        return false;
    }
    static void follow(QWindow* modal)
    {
        for (QWidget* w : {static_cast<QWidget*>(window_), static_cast<QWidget*>(contents_)})
            // Not for a dialog that belongs to the help itself (a warning), which would make a cycle.
            if (w && w->windowHandle() && w->windowHandle() != modal &&
                !(modal && w->windowHandle()->isAncestorOf(modal)))
                w->windowHandle()->setTransientParent(modal);
    }
};

// Shows a window of the help in front, also when it was open behind the others: raise() alone does
// nothing on Wayland, where only an activation brings a window forward.
void present(QWidget* w)
{
    static ModalFollower* follower = nullptr;
    if (!follower) {
        follower = new ModalFollower(qApp);
        qApp->installEventFilter(follower);
    }
    w->winId();  // creates the window handle
    ModalFollower::follow(QGuiApplication::modalWindow());
    if (w->isMinimized())
        w->showNormal();
    else
        w->show();
    w->raise();
    w->activateWindow();
}

HelpWindow* ensureWindow()
{
    if (!window_) {
        window_ = new HelpWindow(doc_);
        QObject::connect(window_, &HelpWindow::contentsRequested, [] { contents(); });
    }
    return window_;
}

}  // namespace

void setFolder(const QString& folder)
{
    folder_ = folder;
}

void topic(const QString& context)
{
    if (qEnvironmentVariableIsSet("PIT_TRACE_HELP"))
        std::fprintf(stderr, "help topic %s\n", context.toUtf8().constData());
    if (context.isEmpty() || !load())
        return;
    const int t = doc_->topicOf(context);
    if (t < 0) {
        QMessageBox::warning(QApplication::activeWindow(), QStringLiteral("Pomoc"),
                             QString::fromUtf8("Temat pomocy nie istnieje."));
        return;
    }
    HelpWindow* w = ensureWindow();
    w->showTopic(t);
    present(w);
}

void contents()
{
    if (qEnvironmentVariableIsSet("PIT_TRACE_HELP"))
        std::fputs("help contents\n", stderr);
    if (!load())
        return;
    if (!contents_) {
        contents_ = new HelpContents(*doc_, findDataFile(folder_, QStringLiteral("pit.cnt")));
        contents_->setAttribute(Qt::WA_DeleteOnClose);
        QObject::connect(contents_, &HelpContents::topicChosen, [](int t) {
            HelpWindow* w = ensureWindow();
            w->showTopic(t);
            present(w);
        });
    }
    present(contents_);
}

void bind(QWidget* window, QAbstractButton* button, const QString& context)
{
    if (button)
        QObject::connect(button, &QAbstractButton::clicked, window, [context] { topic(context); });
    auto* f1 = new QShortcut(QKeySequence(Qt::Key_F1), window);
    f1->setContext(Qt::WidgetWithChildrenShortcut);
    QObject::connect(f1, &QShortcut::activated, window, [context] { topic(context); });
}

HelpWindow* window()
{
    return window_;
}

HelpContents* contentsDialog()
{
    return contents_;
}

}  // namespace Help
