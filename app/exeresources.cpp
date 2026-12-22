#include "exeresources.hpp"

#include "pit/cp1250.hpp"

#include <QDir>

#include <stdexcept>

QString findDataFile(const QString& folder, const QString& name)
{
    const QDir dir(folder);
    for (const QString& entry : dir.entryList(QDir::Files))
        if (entry.compare(name, Qt::CaseInsensitive) == 0)
            return dir.filePath(entry);
    return {};
}

QString fromCp1250(const pit::Bytes& text)
{
    return QString::fromStdString(pit::cp1250_to_utf8(text));
}

ExeResources::ExeResources(const QString& folder)
{
    const QString path = findDataFile(folder, QStringLiteral("Pit2000.exe"));
    if (path.isEmpty())
        throw std::runtime_error("Pit2000.exe not found in " + folder.toStdString());
    exe_ = pit::read_file(path.toStdString());
    module_ = pit::parse_ne(exe_);
}

QImage ExeResources::bitmap(const QString& name) const
{
    if (const auto it = cache_.constFind(name); it != cache_.constEnd())
        return *it;
    QImage img;
    if (const pit::NeResource* r = pit::ne_find(module_, 2, name.toStdString())) {
        try {
            // A bitmap resource is a BMP file without its 14-byte file header: add one, with the
            // pixel offset after the colour table (biClrUsed entries, or 2^bpp up to 8 bpp).
            const pit::ByteView dib = pit::ne_resource_data(exe_, *r);
            const std::uint32_t info = pit::read_u32(dib, 0);
            const std::uint16_t bpp = pit::read_u16(dib, 14);
            const std::uint32_t used = pit::read_u32(dib, 32);
            const std::uint32_t colours = bpp <= 8 ? (used ? used : 1u << bpp) : used;
            const std::uint32_t size = 14 + static_cast<std::uint32_t>(dib.size());
            const std::uint32_t off = 14 + info + 4 * colours;
            QByteArray file;
            file.append("BM", 2);
            for (std::uint32_t v : {size, 0u, off})
                for (int i = 0; i < 4; ++i)
                    file.append(static_cast<char>((v >> (8 * i)) & 0xFF));
            file.append(reinterpret_cast<const char*>(dib.data()), static_cast<qsizetype>(dib.size()));
            img = QImage::fromData(file, "BMP");
        } catch (const pit::FormatError&) {
            img = QImage();
        }
    }
    cache_.insert(name, img);
    return img;
}

std::optional<pit::Menu> ExeResources::menu(const QString& name) const
{
    const pit::NeResource* r = pit::ne_find(module_, 4, name.toStdString());
    if (!r)
        return std::nullopt;
    return pit::parse_menu(pit::ne_resource_data(exe_, *r));
}
