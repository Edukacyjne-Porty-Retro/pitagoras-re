#include "printresults.hpp"

#include "session.hpp"

#include <QFontMetricsF>
#include <QMessageBox>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>

#include <cmath>

namespace {

// The printout's measures, all from the page's size [code 1008:0272]: the font is a fiftieth of the
// height and a 120th of the width, both times 0.8; the columns at 65 and 85 character widths.
struct Metrics {
    double lineHeight;  // the font's cell height
    double charWidth;   // its average character width
};

QFont pageFont(QPainter& p, const Metrics& m)
{
    QFont f;
    f.setFamilies({QStringLiteral("Arial CE"), QStringLiteral("Arial"), QStringLiteral("Liberation Sans")});
    // CreateFont's height is the cell height (ascent + descent); its width the average character's.
    f.setPixelSize(std::max(1, static_cast<int>(std::lround(m.lineHeight))));
    QFontMetricsF fm(f, p.device());
    if (fm.height() > 0)
        f.setPixelSize(std::max(1, static_cast<int>(std::lround(m.lineHeight * m.lineHeight / fm.height()))));
    fm = QFontMetricsF(f, p.device());
    if (fm.averageCharWidth() > 0)
        f.setStretch(std::clamp(static_cast<int>(std::lround(100 * m.charWidth / fm.averageCharWidth())), 1, 4000));
    return f;
}

QString str(const pit::Line& bytes)
{
    return text(bytes);
}

// The Pascal Round of the original (x87: ties to even).
long long roundEven(double v)
{
    return std::llrint(v);
}

}  // namespace

void paintResultsPage(QPainter& p, int width, int height, const ResultsPage& page)
{
    const Metrics m{height / 50.0 * 0.8, width / 120.0 * 0.8};
    int lh = static_cast<int>(roundEven(m.lineHeight));  // +0x19
    const int cw = static_cast<int>(roundEven(m.charWidth));  // +0x1b
    const long long col1 = roundEven(m.charWidth * 65), col2 = roundEven(m.charWidth * 85);

    const QFont font = pageFont(p, m);
    p.setFont(font);
    const QFontMetricsF fm(font, p.device());
    auto extent = [&](const QString& s) { return static_cast<int>(std::lround(fm.horizontalAdvance(s))); };
    auto textOut = [&](double x, double y, const QString& s) { p.drawText(QPointF(x, y + fm.ascent()), s); };
    const QPen solid(Qt::black, 0), dotted(Qt::black, 0, Qt::DotLine);
    p.setPen(solid);
    auto line = [&](double x1, double y1, double x2, double y2) { p.drawLine(QPointF(x1, y1), QPointF(x2, y2)); };

    int x = 60, y = 10;
    // "Pitagoras  Postępy w nauce", ten spaces, the weekday, ", " and the date d.m.yyyy with day and
    // month padded to two digits; underlined two pixels below the text.
    static const char* days[] = {"Niedziela", "Poniedziałek", "Wtorek", "Środa", "Czwartek", "Piątek", "Sobota"};
    const QDate d = page.date;
    const QString title = QString::fromUtf8("Pitagoras  Postępy w nauce") + QString(10, u' ')
                        + QString::fromUtf8(days[d.dayOfWeek() % 7]) + QStringLiteral(", ")
                        + QStringLiteral("%1.%2.%3").arg(d.day(), 2, 10, QLatin1Char('0')).arg(d.month(), 2, 10, QLatin1Char('0')).arg(d.year());
    textOut(x, y, title);
    const int th = static_cast<int>(std::lround(fm.height()));
    line(x, y + th + 2, x + extent(title), y + th + 2);
    y += static_cast<int>(roundEven(lh * 1.5));
    textOut(x, y, QString::fromUtf8("Uczeń: ") + page.student);
    y += static_cast<int>(roundEven(lh * 1.5));
    y += static_cast<int>(roundEven(lh * 1.8));

    long long sum = 0;
    int count = 0;
    for (const pit::Line& record : page.tree) {
        // The line without its "[ids]"; the ids for the totals.
        pit::Line shown = record, ids;
        const auto open = record.find('['), close = record.find(']');
        if (open != pit::Line::npos) {
            const auto end = close == pit::Line::npos || close < open ? record.size() : close + 1;
            shown = record.substr(0, open) + record.substr(end);
            ids = record.substr(open + 1, (close == pit::Line::npos || close < open ? record.size() : close) - open - 1);
        }
        // The tree's characters as lines, a 0.15 line taller [code 1008:0850].
        const int extra = static_cast<int>(roundEven(lh * 0.15));
        lh += extra;
        x = 60;
        for (std::size_t i = 0; i < shown.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(shown[i]);
            if (c == '|' || c == 0xC3 || c == 0xC0 || c == 0xDA) {
                x = 60 + extent(str(shown.substr(0, i)));  // the prefix as stored, box bytes included
                const int mid = lh / 2 + y - 1;
                if (c == '|' || c == 0xC3)
                    line(x, y, x, y + lh);
                if (c == 0xC3)
                    line(x, mid, x + cw - 2, mid);
                if (c == 0xC0) {
                    line(x, y, x, lh / 2 + y);
                    line(x, mid, x + cw, mid);
                }
                if (c == 0xDA) {
                    line(x, mid, x, y + lh);
                    line(x, mid, x + cw - 2, mid);
                }
                shown[i] = ' ';
            }
            // The section and topic marks are not drawn.
            if ((shown[i] == '%' || shown[i] == '*') && i + 1 < shown.size())
                ++i;
            const QString ch = str(shown.substr(i, 1));
            textOut(x, y, ch);
            x += extent(ch);
        }
        lh -= extra;

        const pit::Totals t = page.totals ? page.totals("[" + ids + "]") : pit::Totals{};
        ++count;
        sum += t.progress;
        // The progress after the name, a dotted leader to the first column, then the two figures.
        const QString progress = QString::number(t.progress) + QStringLiteral(" %");
        textOut(x + 2 * cw, y, progress);
        p.setPen(dotted);
        line(x + extent(progress) + 40, lh / 2 + y + 4, col1 - 10, lh / 2 + y + 4);
        p.setPen(solid);
        textOut(col1, y, QStringLiteral("zadania: ") + QString::number(t.solved) + QStringLiteral(" % "));
        textOut(col2, y, QStringLiteral("wynik ") + QString::number(t.score) + QStringLiteral(" % "));
        y += static_cast<int>(roundEven(lh * 1.15));
    }
    y += static_cast<int>(roundEven(lh * 1.8));
    const long long mean = count ? roundEven(static_cast<double>(sum) / count) : 0;
    textOut(static_cast<double>(roundEven(col1 / 5.0)), y,
            QString::fromUtf8("WYNIK OGÓLNY: ") + QString::number(mean) + QStringLiteral(" %"));
}

void printResults(QWidget* parent, const ResultsPage& page)
{
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(QStringLiteral("Pitagoras Wyniki"));
    printer.setFromTo(1, 1);
    QPrintDialog dialog(&printer, parent);
    dialog.setWindowTitle(QString::fromUtf8("Drukowanie wyników"));
    dialog.setMinMax(1, 1);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QPainter p;
    if (!p.begin(&printer)) {
        QMessageBox::warning(parent, QString::fromUtf8("Błąd wydruku"),
                             QString::fromUtf8("'Pitagoras Wyniki' nie wydrukowany. Wystąpił błąd podczas drukowania."));
        return;
    }
    const QRect area = printer.pageLayout().paintRectPixels(printer.resolution());
    paintResultsPage(p, area.width(), area.height(), page);
    p.end();
}
