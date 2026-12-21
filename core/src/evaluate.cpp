// The expression reader, written from the rules in docs/answers.md#the-evaluator.

#include "pit/evaluate.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace pit {

double r48(double v)
{
    if (v == 0 || !std::isfinite(v)) return v;
    int e = 0;
    const double m = std::frexp(std::abs(v), &e);  // m in [0.5, 1)
    if (e < -128) return 0;
    const double q = std::floor(std::ldexp(m, 40) + 0.5);
    return std::copysign(std::ldexp(q, e - 40), v);
}

double real_val(std::string_view text, bool* ok)
{
    const std::string s(text);
    // Pascal Val: optional sign, digits, optional fraction, optional exponent, nothing else.
    std::size_t i = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
    const std::size_t digits = i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
    bool good = i > digits;
    if (i < s.size() && s[i] == '.') {
        ++i;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
    }
    if (good && i < s.size() && (s[i] == 'E' || s[i] == 'e')) {
        ++i;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
        const std::size_t exp = i;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
        good = i > exp;
    }
    good = good && i == s.size();
    if (ok) *ok = good;
    if (!good) return 0;
    const double v = std::strtod(s.c_str(), nullptr);
    return std::isfinite(v) ? r48(v) : v;
}

std::string pascal_fixed(double v, int decimals)
{
    // Exact decimal expansion, then rounded half up in magnitude at the wanted digit.
    char buf[512];
    std::snprintf(buf, sizeof buf, "%.60f", std::abs(v));
    std::string s(buf);
    const std::size_t dot = s.find('.');
    std::string whole = s.substr(0, dot), frac = s.substr(dot + 1);
    const bool up = frac[static_cast<std::size_t>(decimals)] >= '5';
    std::string digits = whole + frac.substr(0, static_cast<std::size_t>(decimals));
    if (up) {
        int k = static_cast<int>(digits.size()) - 1;
        while (k >= 0 && digits[static_cast<std::size_t>(k)] == '9') digits[static_cast<std::size_t>(k--)] = '0';
        if (k < 0) digits.insert(digits.begin(), '1');
        else ++digits[static_cast<std::size_t>(k)];
    }
    const std::size_t w = digits.size() - static_cast<std::size_t>(decimals);
    std::string out = digits.substr(0, w);
    if (decimals > 0) out += "." + digits.substr(w);
    if (std::signbit(v) && v != 0) out.insert(out.begin(), '-');
    return out;
}

namespace {

constexpr char kEnd = '\r';

class Reader {
public:
    explicit Reader(std::string s) : s_(std::move(s)) {}

    Evaluation run()
    {
        next();
        Evaluation e;
        e.value = sum();
        e.error = ch_ == kEnd ? 0 : pos_;
        e.fault = fault_;
        return e;
    }

private:
    void next()
    {
        do {
            ++pos_;
            ch_ = pos_ > static_cast<int>(s_.size()) ? kEnd : s_[static_cast<std::size_t>(pos_ - 1)];
        } while (ch_ == ' ');
    }
    static bool digit(char c) { return c >= '0' && c <= '9'; }

    // The result of one operation, stored as a Real.
    double store(double v)
    {
        if (!std::isfinite(v) || std::abs(v) >= 1.7e38) {
            fault_ = true;
            return 0;
        }
        return r48(v);
    }

    double sum()
    {
        double v = product();
        while (ch_ == '+' || ch_ == '-') {
            const char op = ch_;
            next();
            const double r = product();
            v = store(op == '+' ? v + r : v - r);
        }
        return v;
    }
    double product()
    {
        double v = power();
        while (ch_ == '*' || ch_ == '/') {
            const char op = ch_;
            next();
            const double r = power();
            if (op == '/' && r == 0) {
                fault_ = true;
                v = 0;
            } else {
                v = store(op == '*' ? v * r : v / r);
            }
        }
        return v;
    }
    double power()
    {
        double v = signed_();
        while (ch_ == '^') {
            next();
            if (v == 0) continue;  // the exponent is not read
            const double y = signed_();
            v = store(std::exp(std::log(std::abs(v)) * y));
        }
        return v;
    }
    double signed_()
    {
        if (ch_ == '-') {
            next();
            return -primary();
        }
        return primary();
    }
    double primary()
    {
        if (++depth_ > 200) {
            fault_ = true;
            return 0;
        }
        double v = primary_();
        --depth_;
        return v;
    }
    double primary_()
    {
        if (digit(ch_)) {
            const int start = pos_;
            do next(); while (digit(ch_));
            if (ch_ == '.')
                do next(); while (digit(ch_));
            if (ch_ == 'E') {
                next();
                do next(); while (digit(ch_));
            }
            std::string token = s_.substr(static_cast<std::size_t>(start - 1), static_cast<std::size_t>(pos_ - start));
            return real_val(token);  // with any spaces in it, which Val refuses
        }
        if (ch_ == '(') {
            next();
            const double v = sum();
            if (ch_ == ')') next();
            return v;
        }
        static const char* const names[] = {"ABS", "SQRT", "K", "SIN", "COS", "ARCTAN", "LN", "LOG", "EXP", "FACT"};
        for (int f = 0; f < 10; ++f) {
            const std::string name = names[f];
            if (s_.compare(static_cast<std::size_t>(pos_ - 1), name.size(), name) != 0) continue;
            pos_ += static_cast<int>(name.size()) - 1;
            next();
            const double x = primary();
            switch (f) {
            case 0: return std::abs(x);
            case 1:
                if (x < 0) break;
                return store(std::sqrt(x));
            case 2: return store(x * x);
            case 3: return store(std::sin(x));
            case 4: return store(std::cos(x));
            case 5: return store(std::atan(x));
            case 6:
                if (x <= 0) break;
                return store(std::log(x));
            case 7:
                if (x <= 0) break;
                return store(std::log(x) / std::log(10.0));
            case 8: return store(std::exp(x));
            case 9: {
                if (!(std::abs(x) < 2147483648.0)) break;
                const long n = static_cast<long>(std::trunc(x));
                double r = 1;
                for (long k = 1; k <= n; ++k) {
                    r = store(r * static_cast<double>(k));
                    if (fault_) return 0;
                }
                return r;
            }
            }
            fault_ = true;
            return 0;
        }
        return 0;  // not read: the end check reports the position
    }

    std::string s_;
    int pos_ = 0;
    char ch_ = kEnd;
    int depth_ = 0;
    bool fault_ = false;
};

}  // namespace

Evaluation evaluate(std::string_view text)
{
    std::string s(text);
    for (std::size_t p; (p = s.find("pi")) != std::string::npos;) s.replace(p, 2, "3.14");
    if (!s.empty() && s[0] == '.') s.insert(s.begin(), '0');
    if (!s.empty() && s[0] == '+') s.erase(s.begin());
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return Reader(std::move(s)).run();
}

}  // namespace pit
