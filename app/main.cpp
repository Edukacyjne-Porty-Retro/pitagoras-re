// Qt 6 front end. M0: an empty main window that proves the build on all three platforms.

#include "pit/version.hpp"

#include <QApplication>
#include <QLabel>
#include <QMainWindow>
#include <QString>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pitagoras"));
    QApplication::setApplicationVersion(QString::fromUtf8(pit::port_version().data(),
                                                          static_cast<qsizetype>(pit::port_version().size())));

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Pitagoras 2000"));
    auto* placeholder = new QLabel(QStringLiteral("Pitagoras 2000 – port w budowie"), &window);
    placeholder->setAlignment(Qt::AlignCenter);
    window.setCentralWidget(placeholder);
    window.resize(640, 480);
    window.show();

    return QApplication::exec();
}
