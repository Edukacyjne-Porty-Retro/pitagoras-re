// Qt 6 front end. So far: an empty main window, and the viewer for checking text, maths and
// pictures against the original (M3):
//
//   pitagoras --data <folder> --show <archive>/<member>[#exercise] [--png <file>]
//   pitagoras --data <folder> --show <archive>/<textbook>.DAT#<topic name or number> [--png <file>]
//   pitagoras --data <folder> --show <archive>/<member>#<exercise> --pane [--png <file>]
//   pitagoras --data <folder> --show <archive>/<member>#<exercise> --hint [--png <file>]
// --ops prints the page's drawing operations, laid out with the real fonts, to stdout.

#include "pagepainter.hpp"

#include "pit/markup.hpp"
#include "pit/mathlayout.hpp"
#include "pit/picture.hpp"
#include "pit/version.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QImage>
#include <QLabel>
#include <QMainWindow>
#include <QPainter>
#include <QPixmap>
#include <QScrollArea>
#include <QString>

#include <cstdio>
#include <optional>
#include <utility>

namespace {

// Page geometry of the viewer: the text page's left margin and first line top are traced
// (docs/render.md#text-lines); the width is a placeholder until the windows are ported.
constexpr int kPageWidth = 640;
constexpr int kLeft = 10;
constexpr int kTop = 2;

bool printOps = false;  // --ops

void dumpOps(const std::vector<pit::DrawOp>& ops)
{
    if (!printOps) return;
    for (const auto& op : ops) std::printf("%s\n", pit::describe(op).c_str());
}

std::optional<pit::Rgb> parseColor(const std::string& line)
{
    const auto p = line.find("textcolor");
    if (p == std::string::npos) return std::nullopt;
    int v[3] = {0, 0, 0}, k = 0;
    bool any = false;
    for (std::size_t i = p + 9; i < line.size() && k < 3; ++i) {
        const char c = line[i];
        if (c >= '0' && c <= '9') {
            v[k] = v[k] * 10 + (c - '0');
            any = true;
        } else if (c == ',' && any) {
            ++k;
            any = false;
        }
    }
    auto byte = [](int x) { return static_cast<std::uint8_t>(qBound(0, x, 255)); };
    return pit::Rgb{byte(v[0]), byte(v[1]), byte(v[2])};
}

// Lays out a block of text lines and pictures (docs/render.md); returns the y after it.
// y += 10, a 1 px rule across the page, y += 10 (render.md#text-pages).
int pageRule(int y, std::vector<pit::DrawOp>& ops)
{
    y += 10;
    pit::DrawOp op;
    op.kind = pit::DrawOp::Kind::Polyline;
    op.points = {0, y, kPageWidth, y};
    ops.push_back(op);
    return y + 10;
}

int layoutBlock(const pit::Lines& lines, int y, const pit::FontMetrics& m, std::vector<pit::DrawOp>& ops,
                pit::Rgb& color, pit::PictureAdvance advance = pit::PictureAdvance::Window)
{
    std::vector<std::string> picture;
    bool drewPicture = false;
    const auto flushPicture = [&] {
        if (picture.empty()) return;
        drewPicture = picture.size() > 2;
        y += pit::layout_picture(picture, y, m, &ops, advance);
        picture.clear();
    };
    for (const auto& line : lines) {
        const pit::Classified c = pit::classify(line);
        if (c.cls == pit::LineClass::Picture) {
            picture.push_back(line);
            continue;
        }
        flushPicture();
        const bool afterPicture = std::exchange(drewPicture, false);
        switch (c.cls) {
        case pit::LineClass::Text:
        case pit::LineClass::CrText:
            // An empty line right after a drawn picture takes no height (render.md#the-block).
            if (afterPicture && line.empty()) break;
            y += pit::layout_text_line(line, kLeft, y, m, color, &ops);
            break;
        case pit::LineClass::ExLink:
        case pit::LineClass::Bitmap:
        case pit::LineClass::Inside:
            // Emptied after their action, then drawn as an empty text line (render.md).
            y += pit::layout_text_line("", kLeft, y, m, color, &ops);
            break;
        case pit::LineClass::Color:
            if (auto rgb = parseColor(line)) color = *rgb;
            break;
        case pit::LineClass::Page:
            y = pageRule(y, ops);
            break;
        default:
            break;  // sounds, links: later milestones
        }
    }
    flushPicture();
    return y;
}

QImage paintPage(PageFonts& fonts, const std::vector<pit::DrawOp>& ops, int height)
{
    dumpOps(ops);
    QImage img(kPageWidth, std::max(height + kTop, 100), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    paintOps(p, fonts, ops);
    return img;
}

PageFonts openFonts(const QString& data)
{
    PageFonts fonts(data);
    if (!fonts.symbolLoaded()) std::fputs("pitagoras: PIT-SMB.TTF not found, symbols will be wrong\n", stderr);
    return fonts;
}

bool endsWithDat(const std::string& name)
{
    return QString::fromStdString(name).endsWith(QStringLiteral(".DAT"), Qt::CaseInsensitive);
}

QImage renderTopic(const QString& data, const std::string& archive, const std::string& member,
                   const QString& which)
{
    const std::vector<pit::Topic> topics =
        pit::parse_textbook(pit::member_records(data.toStdString(), archive, member));
    bool isNumber = false;
    const int number = which.toInt(&isNumber);
    const pit::Topic* topic = nullptr;
    for (std::size_t i = 0; i < topics.size() && !topic; ++i) {
        const bool hit = isNumber ? static_cast<int>(i) + 1 == number
                                  : QString::fromStdString(topics[i].first).trimmed().compare(which, Qt::CaseInsensitive) == 0;
        if (hit) topic = &topics[i];
    }
    if (!topic) throw pit::FormatError("no topic " + which.toStdString() + " in " + member);
    PageFonts fonts = openFonts(data);
    std::vector<pit::DrawOp> ops;
    pit::Rgb color;
    const int y = layoutBlock(topic->second, kTop, fonts, ops, color, pit::PictureAdvance::Lowest);
    return paintPage(fonts, ops, y);
}

// The picture pane of the exercise's first question with pictures, as its client area: the
// outer window size from layout_pane, less a frame and caption whose sizes are not traced yet.
QImage renderPane(const QString& data, const std::string& archive, const std::string& member, int number)
{
    const pit::ExerciseFile f = pit::parse_exf(pit::member_records(data.toStdString(), archive, member));
    if (number < 1 || static_cast<std::size_t>(number) > f.exercises.size() || !f.exercises[number - 1])
        throw pit::FormatError("no exercise " + std::to_string(number) + " in " + member);
    for (const auto& q : f.exercises[number - 1]->questions) {
        if (!q.pictures) continue;
        PageFonts fonts = openFonts(data);
        std::vector<pit::DrawOp> ops;
        const pit::PaneSize size = pit::layout_pane(*q.pictures, fonts, &ops);
        dumpOps(ops);
        QImage img(size.width, size.height, QImage::Format_RGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        paintOps(p, fonts, ops);
        return img;
    }
    throw pit::FormatError("exercise " + std::to_string(number) + " in " + member + " has no pictures");
}

// The hints page ("Wskazówki") of the exercise's first question with a help block, or of question
// `question` (1-based) when it is not 0: the whole block as one page, pictures advancing by the
// window rule (render.md#the-block).
QImage renderHint(const QString& data, const std::string& archive, const std::string& member, int number,
                  int question)
{
    const pit::ExerciseFile f = pit::parse_exf(pit::member_records(data.toStdString(), archive, member));
    if (number < 1 || static_cast<std::size_t>(number) > f.exercises.size() || !f.exercises[number - 1])
        throw pit::FormatError("no exercise " + std::to_string(number) + " in " + member);
    int index = 0;
    for (const auto& q : f.exercises[number - 1]->questions) {
        ++index;
        if (!q.help || (question != 0 && index != question)) continue;
        PageFonts fonts = openFonts(data);
        std::vector<pit::DrawOp> ops;
        pit::Rgb color;
        int y = layoutBlock(*q.help, kTop, fonts, ops, color, pit::PictureAdvance::Window);
        // The revealed part of the hints ends with the same rule as a [NX] page break
        // (render.md#text-pages); the whole block is shown here, so it closes the block.
        if (q.help->empty() || pit::classify(q.help->back()).cls != pit::LineClass::Page) y = pageRule(y, ops);
        return paintPage(fonts, ops, y);
    }
    throw pit::FormatError("exercise " + std::to_string(number) + " in " + member + " has no help");
}

QImage renderExercise(const QString& data, const std::string& archive, const std::string& member, int number)
{
    const pit::ExerciseFile f = pit::parse_exf(pit::member_records(data.toStdString(), archive, member));
    if (number < 1 || static_cast<std::size_t>(number) > f.exercises.size() || !f.exercises[number - 1])
        throw pit::FormatError("no exercise " + std::to_string(number) + " in " + member);
    const pit::Exercise& ex = *f.exercises[number - 1];

    PageFonts fonts = openFonts(data);
    std::vector<pit::DrawOp> ops;
    pit::Rgb color;
    int y = kTop;
    if (ex.text) y = layoutBlock(*ex.text, y, fonts, ops, color);
    for (const auto& q : ex.questions) {
        if (!q.text) continue;
        y += 20;
        y = layoutBlock(*q.text, y, fonts, ops, color);
    }
    return paintPage(fonts, ops, y);
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pitagoras"));
    QApplication::setApplicationVersion(QString::fromUtf8(pit::port_version().data(),
                                                          static_cast<qsizetype>(pit::port_version().size())));

    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addVersionOption();
    const QCommandLineOption dataOpt(QStringLiteral("data"), QStringLiteral("The original's folder."),
                                     QStringLiteral("folder"), QStringLiteral("Pitagoras 2000"));
    const QCommandLineOption showOpt(QStringLiteral("show"),
                                     QStringLiteral("Show an exercise, <archive>/<member>[#number], or a textbook topic, <archive>/<member>.DAT#<name or number>."),
                                     QStringLiteral("exercise"));
    const QCommandLineOption pngOpt(QStringLiteral("png"), QStringLiteral("Save the page as PNG and quit."),
                                    QStringLiteral("file"));
    const QCommandLineOption paneOpt(QStringLiteral("pane"),
                                     QStringLiteral("Show the exercise's picture pane instead of its text."));
    const QCommandLineOption opsOpt(QStringLiteral("ops"),
                                    QStringLiteral("Print the drawing operations (real fonts) to stdout."));
    const QCommandLineOption hintOpt(QStringLiteral("hint"),
                                     QStringLiteral("Show the exercise's hints page instead of its text."));
    const QCommandLineOption questionOpt(QStringLiteral("question"),
                                         QStringLiteral("With --hint: the question (1-based) instead of the first with hints."),
                                         QStringLiteral("number"), QStringLiteral("0"));
    cli.addOptions({dataOpt, showOpt, pngOpt, paneOpt, opsOpt, hintOpt, questionOpt});
    cli.process(app);
    printOps = cli.isSet(opsOpt);

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Pitagoras 2000"));
    window.resize(kPageWidth + 20, 480);

    if (cli.isSet(showOpt)) {
        const QString spec = cli.value(showOpt);
        const qsizetype slash = spec.indexOf(u'/'), hash = spec.indexOf(u'#');
        if (slash < 0) {
            std::fputs("pitagoras: --show expects <archive>/<member>[#number]\n", stderr);
            return 2;
        }
        const QString archive = spec.left(slash);
        const QString member = spec.mid(slash + 1, hash < 0 ? -1 : hash - slash - 1);
        const QString which = hash < 0 ? QStringLiteral("1") : spec.mid(hash + 1);
        QImage page;
        try {
            if (endsWithDat(member.toStdString()))
                page = renderTopic(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which);
            else if (cli.isSet(hintOpt))
                page = renderHint(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which.toInt(),
                                  cli.value(questionOpt).toInt());
            else if (cli.isSet(paneOpt))
                page = renderPane(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which.toInt());
            else
                page = renderExercise(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which.toInt());
        } catch (const std::exception& e) {
            std::fprintf(stderr, "pitagoras: %s\n", e.what());
            return 1;
        }
        if (cli.isSet(pngOpt)) return page.save(cli.value(pngOpt)) ? 0 : 1;
        auto* label = new QLabel;
        label->setPixmap(QPixmap::fromImage(page));
        auto* scroll = new QScrollArea;
        scroll->setWidget(label);
        window.setCentralWidget(scroll);
    } else {
        auto* placeholder = new QLabel(QStringLiteral("Pitagoras 2000 – port w budowie"), &window);
        placeholder->setAlignment(Qt::AlignCenter);
        window.setCentralWidget(placeholder);
    }
    window.show();
    return QApplication::exec();
}
