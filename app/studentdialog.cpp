#include "studentdialog.hpp"

#include "widgets.hpp"

#include "exeresources.hpp"

#include "pit/bytes.hpp"

#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>

namespace {

// Client area and controls as recorded in the original (docs/ui.md); the combo box (id 555) is an
// always-open one: an edit field over a list.
constexpr int kWidth = 314, kHeight = 208;

QString defaultName(const QString& folder)
{
    const QString path = findDataFile(folder, QStringLiteral("PIT.NAM"));
    if (path.isEmpty())
        return {};
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QByteArray line = f.readLine();
    while (line.endsWith('\n') || line.endsWith('\r'))
        line.chop(1);
    return fromCp1250(pit::Bytes(line.begin(), line.end()));
}

}  // namespace

StudentDialog::StudentDialog(const QString& folder, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Wybór ucznia"));
    setFixedSize(kWidth, kHeight);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(192, 192, 192));
    setPalette(pal);

    auto* prompt = new QLabel(QStringLiteral("Wybierz ucznia z listy lub dopisz nowego:"), this);
    prompt->move(39, 24);

    edit_ = new QLineEdit(defaultName(folder), this);
    edit_->setGeometry(30, 57, 256, 23);
    edit_->selectAll();
    list_ = new QListWidget(this);
    list_->setGeometry(30, 80, 255, 68);
    list_->addItems(QSettings().value(QStringLiteral("students")).toStringList());
    connect(list_, &QListWidget::currentTextChanged, edit_, &QLineEdit::setText);
    connect(list_, &QListWidget::itemDoubleClicked, this, &StudentDialog::accept);

    auto button = [this](const QString& text, int x) {
        auto* b = new ui::PushButton(text, this);
        b->setGeometry(x, 170, 80, 26);
        return b;
    };
    QPushButton* ok = button(QStringLiteral("OK"), 27);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &StudentDialog::accept);
    connect(button(QStringLiteral("Usuń"), 117), &QPushButton::clicked, this, &StudentDialog::removeSelected);
    button(QStringLiteral("Pomoc"), 207);  // the help viewer is M6
    edit_->setFocus();
}

void StudentDialog::accept()
{
    const QString name = edit_->text().trimmed();
    if (name.isEmpty())
        return;
    if (list_->findItems(name, Qt::MatchExactly).isEmpty())
        list_->addItem(name);
    save();
    student_ = name;
    QDialog::accept();
}

void StudentDialog::removeSelected()
{
    delete list_->takeItem(list_->currentRow());
    save();
}

void StudentDialog::save() const
{
    QStringList names;
    for (int i = 0; i < list_->count(); ++i)
        names << list_->item(i)->text();
    QSettings().setValue(QStringLiteral("students"), names);
}
