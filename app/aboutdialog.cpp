#include "aboutdialog.hpp"

#include "exeresources.hpp"
#include "helpwindow.hpp"
#include "widgets.hpp"

#include "pit/archive.hpp"

#include <QFile>
#include <QGuiApplication>
#include <QPainter>
#include <QScreen>

QImage archiveImage(const QString& dataFolder, const QString& archive, const QString& member)
{
    QFile f(findDataFile(dataFolder, archive));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray all = f.readAll();
    const pit::ByteView d(reinterpret_cast<const std::uint8_t*>(all.constData()), static_cast<std::size_t>(all.size()));
    try {
        for (const pit::ArchiveEntry& e : pit::parse_archive(d).entries) {
            const QString name = fromCp1250(e.name);
            if (name.compare(member, Qt::CaseInsensitive) == 0)
                return QImage::fromData(reinterpret_cast<const uchar*>(e.data.data()), static_cast<int>(e.data.size()), "BMP");
        }
    } catch (const std::exception&) {
    }
    return {};
}

AboutDialog::AboutDialog(const QString& dataFolder, QWidget* parent) : QDialog(parent)
{
    ui::useOriginalKeys(this);
    // The window is centred for 404 × 460, then sized to the picture plus the frame, so the client
    // area is the picture (365 × 400) [code 1028:05c2-06fc; obs: work/m6h/o1.png, where Wine's
    // taller caption cuts 8 pixels off the bottom].
    setWindowTitle(QStringLiteral("O programie"));
    picture_ = archiveImage(dataFolder, QStringLiteral("GPH.RES"), QStringLiteral("n_about.bmp"));
    const QSize size = picture_.isNull() ? QSize(365, 400) : picture_.size();
    setFixedSize(size);
    if (const QScreen* s = QGuiApplication::primaryScreen()) {
        const QRect g = s->geometry();
        move(g.x() + (g.width() - 404) / 2, g.y() + (g.height() - 460) / 2);
    }
    // OK (id 150): 25, height − 78, 82 × 30 in client terms of the original's window height
    // (client + 24): 346 for the picture's 400 [code 1028:0718-0749; obs: 25,346].
    auto* ok = new ui::PushButton(QStringLiteral("OK"), this);
    ok->setGeometry(25, size.height() + 24 - 34 - 25 - 2 - 10 - 4 - 3, 82, 30);
    ok->setDefault(true);
    connect(ok, &QAbstractButton::clicked, this, &QDialog::accept);
    // F1: CharProg [code 1028:03f6].
    Help::bind(this, nullptr, QStringLiteral("CharProg"));
}

void AboutDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    if (!picture_.isNull())
        p.drawImage(0, 0, picture_);
}
