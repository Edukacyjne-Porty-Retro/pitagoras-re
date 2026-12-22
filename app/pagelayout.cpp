#include "pagelayout.hpp"

#include <algorithm>

#include <QtGlobal>

#include <utility>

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

int pageRule(int y, std::vector<pit::DrawOp>& ops, int width)
{
    y += 10;
    pit::DrawOp op;
    op.kind = pit::DrawOp::Kind::Polyline;
    op.points = {0, y, width, y};
    ops.push_back(op);
    return y + 10;
}

namespace {
constexpr int kSoundBack = 14;  // what a `.play` line gives back (render.md)
}  // namespace

int layoutBlock(const pit::Lines& lines, int y, const pit::FontMetrics& m, std::vector<pit::DrawOp>& ops,
                pit::Rgb& color, pit::PictureAdvance advance, int left, int width, std::vector<std::string>* collect)
{
    std::vector<std::string> picture;
    bool drewPicture = false;
    bool afterSound = false;
    const auto flushPicture = [&] {
        if (picture.empty()) return;
        drewPicture = picture.size() > 2;
        y += pit::layout_picture(picture, y, m, &ops, advance);
        picture.clear();
    };
    for (const auto& line : lines) {
        const pit::Classified c = pit::classify(line);
        if (c.cls == pit::LineClass::Picture) {
            (collect ? *collect : picture).push_back(line);
            continue;
        }
        flushPicture();
        const bool afterPicture = std::exchange(drewPicture, false);
        const bool soundBefore = std::exchange(afterSound, false);
        switch (c.cls) {
        case pit::LineClass::Text:
        case pit::LineClass::CrText:
            // An empty line right after a drawn picture takes no height (render.md#the-block).
            if (afterPicture && line.empty()) break;
            y += pit::layout_text_line(line, left, y, m, color, &ops);
            // An empty line right after a sound goes back 14 too (render.md, `.play`).
            if (soundBefore && line.empty()) y -= kSoundBack;
            break;
        case pit::LineClass::Sound:
            // Emptied into an empty text line, then 14 back: 6 pixels [obs: work/m6x/b2, the
            // example's solution starts 6 lower than the port without it].
            y += pit::layout_text_line("", left, y, m, color, &ops) - kSoundBack;
            afterSound = true;
            break;
        case pit::LineClass::ExLink:
        case pit::LineClass::Bitmap:
        case pit::LineClass::Inside:
            // Emptied after their action, then drawn as an empty text line (render.md).
            y += pit::layout_text_line("", left, y, m, color, &ops);
            break;
        case pit::LineClass::Color:
            if (auto rgb = parseColor(line)) color = *rgb;
            break;
        case pit::LineClass::Page:
            y = pageRule(y, ops, width);
            break;
        default:
            break;  // the other classes take no height here
        }
    }
    flushPicture();
    return y;
}

int opsRight(const std::vector<pit::DrawOp>& ops, const pit::FontMetrics& m)
{
    int right = 0;
    for (const pit::DrawOp& op : ops) {
        if (op.kind == pit::DrawOp::Kind::Text && op.points.size() >= 2) {
            int x = op.points[0];
            for (const char c : op.text) x += m.width(op.font, static_cast<unsigned char>(c));
            right = std::max(right, x);
        } else if (op.kind == pit::DrawOp::Kind::Polyline) {
            for (std::size_t i = 0; i + 1 < op.points.size(); i += 2) right = std::max(right, op.points[i]);
        }
    }
    return right;
}
