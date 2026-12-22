#include "studentstore.hpp"

#include "exeresources.hpp"
#include "session.hpp"
#include "systemfont.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace {

pit::Bytes readAll(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray b = f.readAll();
    return pit::Bytes(b.begin(), b.end());
}

bool writeAll(const QString& path, const pit::Bytes& data)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<qint64>(data.size()));
    return f.commit();
}

pit::Line line(const QString& s)
{
    const std::vector<std::uint8_t> b = toCodePage1250(s);
    return pit::Line(b.begin(), b.end());
}

QString str(const pit::Line& l)
{
    return fromCp1250(pit::Bytes(l.begin(), l.end()));
}

}  // namespace

StudentStore::StudentStore(Session& session) : session_(session)
{
    folder_ = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/students");
    QDir().mkpath(folder_);
    // The names the port kept before it had student files (M5): carried into userlist.pit once.
    QSettings settings;
    const QStringList old = settings.value(QStringLiteral("students")).toStringList();
    if (!old.isEmpty() && !QFile::exists(folder_ + QStringLiteral("/userlist.pit"))) {
        std::vector<pit::StudentEntry> list;
        for (const QString& n : old) {
            const pit::Line stem = pit::new_student_stem([&](const pit::Line& s) {
                for (const auto& e : list)
                    if (e.stem == s)
                        return true;
                return false;
            });
            list.push_back({line(n), stem});
        }
        writeAll(folder_ + QStringLiteral("/userlist.pit"), pit::write_userlist(list));
    }
    settings.remove(QStringLiteral("students"));
}

std::vector<pit::StudentEntry> StudentStore::students() const
{
    const pit::Bytes d = readAll(folder_ + QStringLiteral("/userlist.pit"));
    return pit::parse_userlist(pit::ByteView(d.data(), d.size()));
}

QStringList StudentStore::names() const
{
    QStringList out;
    for (const auto& e : students())
        out << str(e.name);
    return out;
}

void StudentStore::removeStudent(const QString& name)
{
    std::vector<pit::StudentEntry> list = students();
    const pit::Line key = line(name);
    std::erase_if(list, [&](const pit::StudentEntry& e) { return e.name == key; });
    writeAll(folder_ + QStringLiteral("/userlist.pit"), pit::write_userlist(list));
}

void StudentStore::choose(const QString& name)
{
    save();
    std::vector<pit::StudentEntry> list = students();
    const pit::Line key = line(name);
    pit::Line stem;
    for (const auto& e : list)
        if (e.name == key)
            stem = e.stem;
    if (stem.empty()) {
        // A new student (1028:0ef1): the first stem with neither a .tst nor a results file.
        const QString ext = str(session_.bankRecords("EXT.DAT").empty() ? pit::Line(".DT1")
                                                                         : session_.bankRecords("EXT.DAT").front());
        stem = pit::new_student_stem([&](const pit::Line& s) {
            const QString base = folder_ + QLatin1Char('/') + str(s);
            for (const auto& e : list)
                if (e.stem == s)
                    return true;
            return QFile::exists(base + QStringLiteral(".tst")) || QFile::exists(base + ext);
        });
        list.push_back({key, stem});
        writeAll(folder_ + QStringLiteral("/userlist.pit"), pit::write_userlist(list));
    }
    name_ = name;
    stem_ = str(stem);
    session_records_.clear();
    load();
}

QString StudentStore::resultsPath() const
{
    const pit::Lines ext = session_.bankRecords("EXT.DAT");
    return folder_ + QLatin1Char('/') + stem_ + str(ext.empty() ? pit::Line(".DT1") : ext.front());
}

QString StudentStore::testsPath() const
{
    return folder_ + QLatin1Char('/') + stem_ + QStringLiteral(".tst");
}

void StudentStore::load()
{
    const pit::Bytes d = readAll(resultsPath());
    results_ = d.empty() ? pit::StudentResults{} : pit::parse_results_partial(pit::ByteView(d.data(), d.size()));
    const pit::Bytes t = readAll(testsPath());
    tests_ = t.empty() ? std::vector<pit::TestItem>{} : pit::parse_tests_partial(pit::ByteView(t.data(), t.size()));
    before_ = totals(wholeGroup());
    if (changed)
        changed();
}

void StudentStore::save()
{
    if (!active())
        return;
    if (!tests_.empty() || QFile::exists(testsPath()))
        writeAll(testsPath(), pit::write_tests(tests_));
    // The original writes nothing when the student has no records (obs: work/m6w).
    if (results_.records.empty() && results_.progress.empty() && !QFile::exists(resultsPath()))
        return;
    writeAll(resultsPath(), pit::write_results(results_));
}

void StudentStore::scopeChanged()
{
    save();
    levels_.reset();
    if (active())
        load();
    else if (changed)
        changed();
}

const pit::LevelInfo& StudentStore::levels()
{
    if (!levels_)
        levels_ = pit::level_info(session_.data(), session_.levels());
    return *levels_;
}

pit::Totals StudentStore::totals(const pit::Line& group)
{
    return pit::totals(results_.records, group, levels());
}

pit::Lines StudentStore::groups(const char* member)
{
    pit::Lines out;
    for (const auto& r : session_.bankRecords(member)) {
        if (r == "/E/")
            break;
        if (!r.empty())
            out.push_back(r);
    }
    return out;
}

pit::Line StudentStore::wholeGroup()
{
    const pit::Lines g = groups("SESSION.DAT");
    return g.empty() ? pit::Line() : g.front();
}

pit::Line StudentStore::levelCode(const pit::Line& archive)
{
    const pit::Lines list = session_.data().records(archive, "list.dat");
    return list.empty() ? pit::Line() : list.front();
}

void StudentStore::record(const pit::ChooserEntry& entry, int exercise, int percent, const pit::Line& codes)
{
    pit::ResultRecord r;
    r.file = static_cast<std::uint16_t>(session_.data().member_index(entry.archive, entry.member));
    r.topics = pit::topic_ids(codes, session_.bankRecords("TREE_ID.DAT"));
    r.percent = static_cast<std::uint8_t>(std::clamp(percent, 0, 255));
    const QDateTime now = QDateTime::currentDateTime();
    r.day = static_cast<std::uint8_t>(now.date().day());
    r.month = static_cast<std::uint8_t>(now.date().month());
    r.year = static_cast<std::uint16_t>(now.date().year());
    r.hour = static_cast<std::uint8_t>(now.time().hour());
    r.minute = static_cast<std::uint8_t>(now.time().minute());
    const auto code = pit::pascal_val(levelCode(entry.archive));
    r.level = static_cast<std::uint8_t>(code ? *code : 0);
    pit::record_result(session_records_, r, exercise);
    if (active()) {
        pit::record_result(results_.records, r, exercise);
        save();
    }
    if (changed)
        changed();
}

int StudentStore::chooseExercise(const pit::ChooserEntry& entry, int count)
{
    const int file = session_.data().member_index(entry.archive, entry.member);
    return pit::choose_exercise(results_.records, file, levelCode(entry.archive), count, [](int n) {
        return n > 0 ? static_cast<int>(QRandomGenerator::global()->bounded(n)) : 0;
    });
}

const pit::ResultRecord* StudentStore::previous(const pit::ChooserEntry& entry)
{
    const int file = session_.data().member_index(entry.archive, entry.member);
    return pit::previous_result(results_.records, file, levels().codes);
}

void StudentStore::addProgressToday()
{
    if (!active())
        return;
    const QDate d = QDate::currentDate();
    pit::add_progress(results_.progress,
                      {static_cast<std::uint8_t>(totals(wholeGroup()).progress), static_cast<std::uint8_t>(d.day()),
                       static_cast<std::uint8_t>(d.month()), static_cast<std::uint16_t>(d.year())});
}

std::vector<pit::TestRow> StudentStore::testRows(const std::function<int(const pit::Line&, const pit::Line&)>& exercises)
{
    return pit::test_rows(session_.data(), session_.levels(), session_.bankRecords("MTREE.DAT"),
                          session_.bankRecords("TESTS.DAT"), tests_, exercises);
}

void StudentStore::testStarted(const pit::Line& code, int number)
{
    pit::test_started(tests_, code, number);
    save();
}

void StudentStore::testEnded(const pit::Line& code, int number, int percent, int seconds)
{
    pit::test_ended(tests_, code, number, percent, seconds);
    save();
    if (changed)
        changed();
}
