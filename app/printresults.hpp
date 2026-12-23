#pragma once

// "Drukuj wyniki..." (370, the toolbar's Drukuj; docs/results.md#drukuj-wyniki): one page with the
// student's results for every line of the Zadania tree, drawn as the original's printout object
// does, scaled to the page's printable area.

#include "pit/markup.hpp"
#include "pit/results.hpp"

#include <QDate>
#include <QString>

#include <functional>
#include <vector>

class QPainter;
class QWidget;

struct ResultsPage {
    QString student;
    QDate date;
    pit::Lines tree;                                       // MTREE.DAT's lines, as stored
    std::function<pit::Totals(const pit::Line&)> totals;  // of a group "[ids]"
};

// Draws the page on a device of width × height pixels (the printable area: HORZRES × VERTRES).
void paintResultsPage(QPainter& p, int width, int height, const ResultsPage& page);

// The print dialog ("Drukowanie wyników"), then the page; reports a failure as the original's
// "'Pitagoras Wyniki' nie wydrukowany. …" box.
void printResults(QWidget* parent, const ResultsPage& page);
