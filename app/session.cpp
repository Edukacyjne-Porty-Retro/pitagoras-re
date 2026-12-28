#include "session.hpp"

#include "exeresources.hpp"

#include "pit/cp1250.hpp"
#include "pit/strings.hpp"

#include <QDir>
#include <QFile>
#include <QSettings>

namespace {

pit::Bytes readData(const QString& folder, const char* name)
{
    QFile f(findDataFile(folder, QString::fromLatin1(name)));
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QByteArray b = f.readAll();
    return pit::Bytes(b.begin(), b.end());
}

} // namespace

QString text(const pit::Line& line)
{
    return QString::fromStdString(
        pit::cp1250_to_utf8(pit::ByteView(reinterpret_cast<const std::uint8_t*>(line.data()), line.size())));
}

Session::Session(const QString& folder) : folder_(folder), data_(folder.toStdString())
{
    wrd_ = data_.records("CONTROL.DAT", "PIT.WRD");
    QSettings settings;
    const QByteArray saved = settings.value(QStringLiteral("zakres")).toByteArray();
    if (!saved.isEmpty()) {
        setScope(pit::parse_zk(pit::Bytes(saved.begin(), saved.end())));
        return;
    }
    // The original's own files, as its installer left them.
    const pit::Bytes zk = readData(folder, "ZK.DAT");
    scope_ = pit::parse_zk(zk);
    bank_ = pit::bank_name(readData(folder, "BANK.CFG"));
    if (bank_.empty()) bank_ = pit::scope_bank(scope_);
    const pit::Bytes lst = readData(folder, "PIT.LST");
    try {
        pit::Lines recs;
        for (const auto& r : pit::parse_strings(lst)) recs.emplace_back(r.begin(), r.end());
        levels_ = pit::pit_lst_levels(recs);
    } catch (const pit::FormatError&) {
        levels_ = pit::scope_levels(scope_, data_.records("CONTROL.DAT", "MOD.DAT"));
    }
}

void Session::setScope(const pit::Scope& s)
{
    scope_ = s;
    bank_ = pit::scope_bank(s);
    levels_ = pit::scope_levels(s, data_.records("CONTROL.DAT", "MOD.DAT"));
    QByteArray zk(1, static_cast<char>(s.scope));
    for (bool c : s.checked) zk.append(c ? 1 : 0);
    QSettings().setValue(QStringLiteral("zakres"), zk);
}

std::array<bool, 10> Session::installedLevels()
{
    // The entries of MOD.DAT, looked up by name [code 1010:0a10-0af2].
    std::array<bool, 10> found{};
    const QStringList files = QDir(folder_).entryList(QDir::Files);
    const pit::Lines mod = data_.records("CONTROL.DAT", "MOD.DAT");
    for (std::size_t k = 0; k < found.size() && k < mod.size(); ++k)
        found[k] = files.contains(text(mod[k]), Qt::CaseInsensitive);
    return found;
}

QString Session::word(const char* key)
{
    return text(pit::wrd_value(wrd_, key));
}

std::vector<pit::TreeNode> Session::zadaniaTree()
{
    return pit::shown_tree(pit::parse_tree(bankRecords("MTREE.DAT")), [this](const pit::TreeNode& n) {
        return !pit::chooser_entries(data_, levels_, n.ids, false).empty();
    });
}

pit::Lines Session::bankRecords(const char* member)
{
    return data_.records(bank_, member);
}
