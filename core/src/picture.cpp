// Pictures on text pages. The rules, with their evidence, are in docs/render.md#pictures; this
// file implements them and adds nothing of its own except where a comment says so.

#include "pit/picture.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace pit {

namespace {

constexpr double kPi = 3.14159265358979323846;

bool has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }

std::string upper(std::string s)
{
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}

// Rounding of the original's FISTP in the default mode: half to even, into 32 bits (out of range
// or NaN: 0x80000000), of which the callers keep the low 16 bits.
// The value as Turbo Pascal's 6-byte Real holds it: the mantissa cut to 40 bits, rounded half up
// by the 41st bit; tiny values become 0 (render.md, "Numbers") [code 1128:1172-11a7].
double r48(double v)
{
    if (v == 0 || !std::isfinite(v)) return v;
    int e = 0;
    const double m = std::frexp(std::abs(v), &e);  // m in [0.5, 1)
    if (e < -128) return 0;
    const double q = std::floor(std::ldexp(m, 40) + 0.5);
    return std::copysign(std::ldexp(q, e - 40), v);
}

int rnd(double v)
{
    if (!(std::abs(v) < 2147483647.0)) return 0;
    return static_cast<std::int16_t>(static_cast<std::uint32_t>(std::lrint(v)) & 0xffffu);
}

// The text after the n-th comma of the line (\text), at most 100 bytes of the line considered.
std::string after_commas(std::string s, int n)
{
    if (s.size() > 100) s.resize(100);
    for (int k = 0; k < n; ++k) {
        const std::size_t p = s.find(',');
        if (p == std::string::npos) break;
        s.erase(0, p + 1);
    }
    return s;
}

void erase_first(std::string& s, char c)
{
    const std::size_t p = s.find(c);
    if (p != std::string::npos) s.erase(p, 1);
}

class Interp {
public:
    Interp(int y, const FontMetrics& m, std::vector<DrawOp>* ops, bool text_page = true)
        : y_(y), m_(m), ops_(ops), text_page_(text_page)
    {
    }

    void run(const std::vector<std::string>& lines)
    {
        for (std::string line : lines) {
            while (!line.empty() && line.back() == ' ') line.pop_back();
            first_chain(line);
            if (has(line, "\\axis")) axis();
            second_chain(line);
        }
    }

    int min_distance() const { return min_d_; }
    int max_height() const { return max_h_; }
    int max_y() const { return max_y_; }
    int extent_x() const { return extent_x_; }
    int extent_y() const { return extent_y_; }

private:
    // --- Arguments -----------------------------------------------------------------------------

    double num(const std::string& line, int n) const
    {
        return picture_number(picture_field(line, n));
    }
    int inum(const std::string& line, int n) const
    {
        return static_cast<int>(std::strtol(picture_field(line, n).c_str(), nullptr, 10));
    }

    // --- Coordinates ---------------------------------------------------------------------------

    void note_y(int r)
    {
        min_d_ = std::min(min_d_, std::abs(r - y_));
        if (!axes_ && std::abs(r) > max_y_) max_y_ = r;
    }
    // The largest mapped x and y that lie within the current window's right and bottom edges
    // (DS:3aa0, DS:3aa2); the picture pane is sized from them (render.md, "The picture pane").
    static void note_extent(int r, int edge, int& extent)
    {
        if (r >= 0 && r > extent && r <= edge) extent = r;
    }
    int X(double u)
    {
        const int r = rnd(left_ + std::abs(u - a_) * sx_);
        note_extent(r, right_, extent_x_);
        return r;
    }
    int Y(double v)
    {
        const int r = rnd(top_ + std::abs(v - b_) * sy_);
        note_y(r);
        note_extent(r, bottom_, extent_y_);
        return r;
    }
    // The axis mapping (render.md, "Axis mapping"), quirks included.
    int AX(double u)
    {
        int r = rnd(left_ + std::abs(u - a_) * sx_);
        if (a_ < 0) {
            if (u < a_) r = rnd(left_ - (a_ - u) * sx_);
            else if (u > c_) r = rnd(right_ + (u - b_) * sx_);
        }
        if (a_ > 0) {
            if (u > a_) r = rnd(left_ - (u - a_) * sx_);
            if (u < c_) r = rnd(right_ + (c_ - u) * sx_);
        }
        note_extent(r, right_, extent_x_);
        return r;
    }
    int AY(double v)
    {
        int r = rnd(top_ + std::abs(v - d_) * sy_);
        if (d_ < 0) {
            if (v < d_) r = rnd(top_ - (d_ - v) * sy_);
            else if (v > b_) r = rnd(bottom_ + (v - b_) * sy_);
        }
        if (d_ > 0) {
            if (v > d_) r = rnd(top_ - (v - d_) * sy_);
            if (v < b_) r = rnd(bottom_ + (b_ - v) * sy_);
        }
        note_y(r);
        note_extent(r, bottom_, extent_y_);
        return r;
    }

    // --- Output --------------------------------------------------------------------------------

    void line(std::vector<int> pts, bool dotted = false)
    {
        if (!ops_) return;
        DrawOp op;
        op.kind = DrawOp::Kind::Polyline;
        op.points = std::move(pts);
        op.dotted = dotted;
        ops_->push_back(std::move(op));
    }
    void text(FontId f, int x, int y, std::string s)
    {
        if (!ops_) return;
        DrawOp op;
        op.kind = DrawOp::Kind::Text;
        op.font = f;
        op.text = std::move(s);
        op.points = {x, y};
        op.color = color_;
        ops_->push_back(std::move(op));
    }
    void shape(DrawOp::Kind k, std::vector<int> pts, bool filled = false, Rgb fill = {})
    {
        if (!ops_) return;
        DrawOp op;
        op.kind = k;
        op.points = std::move(pts);
        op.filled = filled;
        op.fill = fill;
        ops_->push_back(std::move(op));
    }
    void pixel(int x, int y)
    {
        if (!ops_) return;
        DrawOp op;
        op.kind = DrawOp::Kind::Pixel;
        op.points = {x, y};
        op.color = color_;
        ops_->push_back(std::move(op));
    }

    void set_scales()
    {
        sx_ = rx_ != 0 ? r48(std::abs((right_ - left_) / rx_)) : 0;
        sy_ = ry_ != 0 ? r48(std::abs((bottom_ - top_) / ry_)) : 0;
    }

    // --- Commands ------------------------------------------------------------------------------

    void first_chain(const std::string& s)
    {
        const std::string up = upper(s);
        if (has(s, "\\window")) window(s);
        else if (has(up, "\\COLOR")) {
            // Recreates the pens in this colour, but every later drawing recreates them in black.
        } else if (has(up, "\\TEXTCOLOR")) {
            color_ = {static_cast<std::uint8_t>(inum(s, 1)), static_cast<std::uint8_t>(inum(s, 2)),
                      static_cast<std::uint8_t>(inum(s, 3))};
        } else if (has(s, "\\scale")) scale(s);
        else if (has(s, "\\linefn")) linefn(s);
        else if (has(s, "\\text")) text_cmd(s);
        else if (has(s, "\\point")) {
            const double u = num(s, 1), v = num(s, 2);
            const int l = X(u) - 2, t = Y(v) - 2, r = X(u) + 2, b = Y(v) + 2;
            shape(DrawOp::Kind::Ellipse, {l, t, r, b}, true, Rgb{});
        } else if (has(s, "\\dotted")) dotted_ = true;
        else if (has(s, "\\solid")) dotted_ = false;
        else if (has(s, "\\draw")) {
            const double u1 = num(s, 1), v1 = num(s, 2), u2 = num(s, 3), v2 = num(s, 4);
            const int x1 = X(u1), y1 = Y(v1), x2 = X(u2), y2 = Y(v2);
            line({x1, y1, x2, y2}, dotted_);
        }
    }

    void second_chain(const std::string& s)
    {
        static const char* const plots[] = {
            "\\squarefn", "\\cos",    "\\ctg",   "\\ftrln", "\\twofn2", "\\tg",
            "\\sin",      "\\powerln", "\\logln", "\\cube",  "\\cubeoversqr", "\\poly4",
            "\\poly6",    "\\cls",    "\\sqrbsqrt", "\\sqroversqr"};
        if (has(s, "\\segment")) return segment(s);
        for (const char* p : plots)
            if (has(s, p)) return plot(p + 1, s);
        if (has(s, "\\ellipse")) ellipse(s);
    }

    void window(const std::string& s)
    {
        left_ = 7 * inum(s, 1);
        top_ = y_ + rnd(7 * inum(s, 2) * 75 / 30.0);
        right_ = 7 * inum(s, 3);
        bottom_ = y_ + rnd(7 * inum(s, 4) * 75 / 30.0);
        if (text_page_) {  // DS:3a9e
            bottom_ = bottom_ - top_ + y_;
            right_ = right_ - left_;
            left_ = 10;
            top_ = y_ + 10;
        }
        std::string t = s.substr(0, 100);
        erase_first(t, 'n');
        if (has(t, "n")) {
            top_ = y_ + 7 * inum(s, 2);
            bottom_ = y_ + 7 * inum(s, 4);
        }
        set_scales();
        max_h_ = std::max(max_h_, std::abs(bottom_ - top_));
        if (ops_) shape(DrawOp::Kind::Clip, {left_, top_, right_ + 4, bottom_ + 3});
    }

    void scale(const std::string& s)
    {
        a_ = num(s, 1);
        b_ = num(s, 2);
        c_ = num(s, 3);
        d_ = num(s, 4);
        rx_ = r48(std::abs(c_) + std::abs(a_));
        ry_ = r48(std::abs(d_) + std::abs(b_));
        set_scales();
    }

    void text_cmd(const std::string& s)
    {
        const double u = num(s, 1), v = num(s, 2);
        std::string t = after_commas(s, 2);
        if (!has(t, "$") && !has(t, "\\")) {
            const int x = X(u), y = Y(v);
            text(FontId::Base, x, y, t);
            return;
        }
        erase_first(t, '$');
        t.erase(std::remove(t.begin(), t.end(), '$'), t.end());
        const int x = X(u), y = Y(v);
        const MathBox b = layout_math(t, x, y, m_, color_, nullptr, false);
        const int x2 = X(u), y2 = Y(v) + b.up;
        if (ops_) layout_math(t, x2, y2, m_, color_, ops_, false);
    }

    void axes()
    {
        axes_ = true;
        max_y_ = std::max(max_y_, bottom_);
        const int x0 = AX(0);
        line({x0, top_, AX(0), bottom_});
        const int y0 = AY(0);
        line({left_, y0, right_, AY(0)});
        line({AX(0), top_, AX(0) + 4, top_ + 5});
        line({AX(0), top_, AX(0) - 4, top_ + 5});
        line({right_, AY(0), right_ - 5, AY(0) - 4});
        line({right_, AY(0), right_ - 5, AY(0) + 4});
        text(FontId::Small, AX(1) - 3, AY(0) + 2, "1");
        if (sx_ > 3) {
            const double end = std::max(a_, c_);
            double v = std::min(a_, c_);
            do {
                line({AX(v), AY(0) - 2, AX(v), AY(0) + 2});
                v += 1;
            } while (v < end);
        }
        if (sy_ > 3) {
            const double end = std::max(b_, d_);
            double v = std::min(b_, d_) + 1;
            do {
                line({AX(0) - 2, AY(v), AX(0) + 2, AY(v)});
                v += 1;
            } while (v < end + 1);
        }
    }

    void linefn(const std::string& s)
    {
        const double p = num(s, 1), q = num(s, 2), r = num(s, 3);
        axes();
        if (q == 0) return;
        // The axes leave the stock black pen selected, so the line is solid whatever the style.
        const double y1 = -(p * a_ + r) / q, y2 = -(p * c_ + r) / q;
        const int x1 = AX(a_), py1 = AY(y1), x2 = AX(c_), py2 = AY(y2);
        line({x1, py1, x2, py2});
    }

    // The function plots (render.md, "Function plots").
    void plot(const std::string& cmd, const std::string& s)
    {
        if (cmd == "cls") return;
        axes();
        double p[9] = {};
        for (int i = 1; i <= 8; ++i) p[i] = num(s, i);
        const double step = 1 / sx_;
        const bool from_step = cmd == "squarefn" || cmd == "poly4" || cmd == "poly6";
        double x = from_step ? a_ + step : a_;
        if (cmd == "logln") x = -p[4] / p[3] + 0.001 + step;
        const bool own_pen = cmd == "squarefn";
        const bool poly = cmd == "poly4" || cmd == "poly6";
        const auto in_range = [](double v) { return v < 10000 && v > -10000; };
        const auto quad = [&](int i, double t) { return p[i] * t * t + p[i + 1] * t + p[i + 2]; };
        std::vector<int> pts;
        bool first = true;
        long count = 0;
        const auto flush = [&] {
            if (pts.size() >= 4) line(std::move(pts), own_pen && dotted_);
            pts.clear();
        };
        do {
            const double t = p[3] * x + p[4] * kPi;
            bool skip = false;
            if (cmd == "squarefn") y_plot_ = quad(1, x);
            else if (cmd == "sin") y_plot_ = p[1] + p[2] * std::sin(t);
            else if (cmd == "cos") y_plot_ = p[1] + p[2] * std::cos(p[3] + x + p[4] * kPi);
            else if (cmd == "tg") {
                const double v = p[1] + p[2] * std::sin(t) / std::cos(t);
                if (in_range(v) && std::cos(t) != 0) y_plot_ = v;
            } else if (cmd == "ctg") {
                if (std::sin(t) == 0) skip = true;
                else if (const double v = p[1] + p[2] * std::cos(t) / std::sin(t); in_range(v))
                    y_plot_ = v;
            } else if (cmd == "ftrln") {
                if (p[7] == 1) y_plot_ = p[1] + p[2] * std::sin(t);
                else if (p[7] == 2) y_plot_ = p[1] + p[2] * std::cos(t);
                else if (p[7] == 3 && t != 0) y_plot_ = p[1] + p[2] * std::sin(t) / t;
            } else if (cmd == "twofn2") y_plot_ = p[4] > x ? quad(1, x) : quad(5, x);
            else if (cmd == "powerln") {
                const double e = p[6] == 0 ? p[3] * x + p[4] : std::abs(p[3] * x + p[4]);
                y_plot_ = p[1] * std::exp(e * std::log(p[2])) + p[5];
            } else if (cmd == "logln") {
                double v = p[1] * std::log(std::abs(p[3] * x + p[4])) / std::log(p[2]);
                if (p[6] != 0) v = std::abs(v);
                v += p[5];
                if (p[7] != 0) v = std::abs(v);
                y_plot_ = v;
            } else if (cmd == "cube") y_plot_ = ((p[1] * x + p[2]) * x + p[3]) * x + p[4];
            else if (cmd == "cubeoversqr")
                y_plot_ = (((p[1] * x + p[2]) * x + p[3]) * x + p[4]) / quad(5, x);
            else if (poly) {
                const int n = cmd == "poly4" ? 5 : 7;
                double v = 0;
                for (int i = 1; i <= n; ++i) v = v * x + p[i];
                y_plot_ = v;
            } else if (cmd == "sqrbsqrt") {
                const double r = quad(4, x);
                if (!(r > 0)) skip = true;
                else if (const double v = quad(1, x) * std::sqrt(r); in_range(v)) y_plot_ = v;
            } else if (cmd == "sqroversqr") {
                const double d = quad(4, x);
                if (d == 0) skip = true;
                else if (const double v = quad(1, x) / d; in_range(v)) y_plot_ = v;
            }
            if (!skip) {
                const int px = AX(x), py = AY(y_plot_);
                if (first) {
                    flush();
                    pts = {px, py};
                    first = false;
                }
                // \poly4 and \poly6 leave the pen where it is for |y| >= 1000.
                if (!poly || std::abs(y_plot_) < 1000) {
                    pts.push_back(px);
                    pts.push_back(py);
                }
            }
            const double next = x + step;
            // Port guard: the original would loop for ever where the step is lost in x, or run
            // past any sensible width (damaged input).
            if (next == x || ++count > 1000000) break;
            x = next;
        } while (x < c_);
        flush();
        if (cmd == "ftrln" && p[8] == 1 && p[2] != 0)
            line({AX(a_), AY(p[5] * a_ + p[6]), AX(c_), AY(p[5] * c_ + p[6])});
    }

    void axis()
    {
        const int l = left_, r = right_;
        line({l, Y(0), r, Y(0)});
        text(FontId::Base, X(0) - 3, Y(0) + 2, "0");
        text(FontId::Base, X(1) - 3, Y(0) + 2, "1");
        line({X(0), Y(0) - 3, X(0), Y(0) + 3});
        line({X(1), Y(0) - 3, X(1), Y(0) + 3});
    }

    void segment(std::string s)
    {
        s = s.substr(0, 100);
        const bool closed_l = has(s, "["), closed_r = has(s, "]");
        for (const char c : {'[', ']', '(', ')'}) erase_first(s, c);
        const double a = num(s, 1), b = num(s, 2);
        shape(DrawOp::Kind::Hatch, {X(a), Y(0) - 20, X(b), Y(0)});
        const Rgb black{}, white{255, 255, 255};
        shape(DrawOp::Kind::Ellipse, {X(a) - 3, Y(0) - 3, X(a) + 3, Y(0) + 3}, true,
              closed_l ? black : white);
        shape(DrawOp::Kind::Ellipse, {X(b) - 3, Y(0) - 3, X(b) + 3, Y(0) + 3}, true,
              closed_r ? black : white);
    }

    void ellipse(const std::string& s)
    {
        const double cx = num(s, 1), cy = num(s, 2), rx = num(s, 3), ry = num(s, 4);
        const std::string t = s.substr(0, 100);
        double a1 = 0, a2 = 360;
        if (std::count(t.begin(), t.end(), ',') >= 4) {
            a1 = num(s, 5);
            a2 = num(s, 6);
        }
        if (a1 == 0 && a2 == 0) a2 = 360;
        const double start = a1, end = a2 < a1 ? a1 * 2 + a2 : a2;
        const auto px = [&](int deg) { return X(cx + rx * std::sin(deg * kPi / 180)); };
        const auto py = [&](int deg) { return Y(cy + ry * std::cos(deg * kPi / 180)); };
        int t_deg = rnd(start);
        const int last = rnd(end);
        if (dotted_) {
            int count = 0;
            do {
                t_deg = rnd(t_deg + 1.0);
                if (++count % 5 != 0) {
                    const int x = px(t_deg - 90), y = py(t_deg - 90);
                    pixel(x, y);
                } else {
                    t_deg = rnd(t_deg + 3.0);
                }
            } while (t_deg < last);
            return;
        }
        std::vector<int> pts;
        do {
            t_deg = rnd(t_deg + 1.0);
            const int x = px(t_deg + 90), y = py(t_deg + 90);
            if (pts.empty()) pts = {x, y};
            pts.push_back(x);
            pts.push_back(y);
        } while (t_deg < last);
        line(std::move(pts));
    }

    int y_;
    const FontMetrics& m_;
    std::vector<DrawOp>* ops_;
    bool text_page_;
    int left_ = 0, top_ = 0, right_ = 0, bottom_ = 0;
    double sx_ = 0, sy_ = 0, rx_ = 1, ry_ = 1;
    double a_ = 0, b_ = 0, c_ = 0, d_ = 0;
    Rgb color_{};
    bool dotted_ = false;
    bool axes_ = false;
    int max_y_ = 0;
    double y_plot_ = 0;  // one y for the whole picture (render.md, "Function plots")
    int max_h_ = 0;
    int min_d_ = 20000;
    int extent_x_ = 0, extent_y_ = 0;
};

}  // namespace

std::string picture_field(const std::string& line, int n)
{
    std::string s = line;
    if (const std::size_t sp = s.find(' '); sp != std::string::npos) s.erase(0, sp + 1);
    if (const std::size_t dollar = s.find('$'); dollar != std::string::npos) {
        s.erase(dollar);
        s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
        s += 'a';
    }
    std::size_t i = 0;
    for (int commas = 0; commas < n - 1; ++i) {
        if (i >= s.size()) return {};  // the original reads past the string here
        if (s[i] == ',') ++commas;
    }
    std::string f;
    do {
        if (i < s.size() && s[i] != ',') f += s[i];
        ++i;
    } while (i < s.size() && s[i] != ',');
    return f;
}

namespace {

// Port reading of the shared number parser (1080:0904), until it is traced in M4: sums of
// products of factors; a factor is an optional sign, then a decimal, [factor]s(x) for
// factor * sqrt(x), or a parenthesised expression.
class NumberReader {
public:
    explicit NumberReader(std::string s) : s_(std::move(s)) {}
    double read() { return sum(); }

private:
    char peek() const { return i_ < s_.size() ? s_[i_] : '\0'; }
    double sum()
    {
        double v = product();
        while (peek() == '+' || peek() == '-') {
            const char op = s_[i_++];
            const double r = product();
            v = op == '+' ? v + r : v - r;
        }
        return v;
    }
    double product()
    {
        double v = factor();
        while (peek() == '*' || peek() == '/') {
            const char op = s_[i_++];
            const double r = factor();
            v = op == '*' ? v * r : v / r;
        }
        return v;
    }
    double factor()
    {
        if (++depth_ > 64) return 0;
        double v = 0;
        if (peek() == '-') {
            ++i_;
            v = -factor();
        } else if (peek() == '+') {
            ++i_;
            v = factor();
        } else if (peek() == '(') {
            ++i_;
            v = sum();
            if (peek() == ')') ++i_;
        } else if (peek() == 's' && i_ + 1 < s_.size() && s_[i_ + 1] == '(') {
            i_ += 2;
            v = std::sqrt(sum());
            if (peek() == ')') ++i_;
        } else {
            const char* begin = s_.c_str() + i_;
            char* end = nullptr;
            v = std::strtod(begin, &end);
            if (end == begin) {
                if (i_ < s_.size()) ++i_;  // skip what is not understood
            } else {
                i_ += static_cast<std::size_t>(end - begin);
            }
            if (peek() == 's' || peek() == '(') v *= factor();  // 2s(3), 2(3)
        }
        --depth_;
        return v;
    }

    std::string s_;
    std::size_t i_ = 0;
    int depth_ = 0;
};

}  // namespace

double picture_number(const std::string& field)
{
    std::string f;
    for (const char c : field)
        if (c != ' ') f += c;
    return r48(NumberReader(f).read());
}

int layout_picture(const std::vector<std::string>& lines, int y, const FontMetrics& m,
                   std::vector<DrawOp>* ops, PictureAdvance advance)
{
    if (lines.size() <= 2) return 0;
    Interp measure(y, m, nullptr);
    measure.run(lines);
    Interp draw(y - measure.min_distance(), m, ops);
    draw.run(lines);
    if (ops) {
        DrawOp op;
        op.kind = DrawOp::Kind::Clip;
        ops->push_back(std::move(op));
    }
    if (advance == PictureAdvance::Lowest) return std::abs(draw.max_y() - y) + 17;
    return draw.max_height() - 6;
}

PaneSize layout_pane(const std::vector<std::string>& lines, const FontMetrics& m, std::vector<DrawOp>* ops)
{
    Interp draw(kPaneTop, m, ops, false);
    draw.run(lines);
    if (ops) {
        DrawOp op;
        op.kind = DrawOp::Kind::Clip;
        ops->push_back(std::move(op));
    }
    return {draw.extent_x() + 50, draw.extent_y() + 60};
}

}  // namespace pit
