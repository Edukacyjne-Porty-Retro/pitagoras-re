#include "studentdialog.hpp"

#include "helpwindow.hpp"
#include "widgets.hpp"

#include "exeresources.hpp"
#include "studentstore.hpp"

#include "pit/bytes.hpp"

#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>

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

// The list as Tab reaches it: Qt would make the first student current, and so replace the name typed.
class StudentList : public QListWidget {
public:
    using QListWidget::QListWidget;

protected:
    void focusInEvent(QFocusEvent* e) override
    {
        QAbstractScrollArea::focusInEvent(e);
        viewport()->update();
    }
};

}  // namespace

StudentDialog::StudentDialog(const QString& folder, StudentStore& store, QWidget* parent, const QString& last)
    : QDialog(parent), store_(store)
{
    ui::useOriginalKeys(this);
    setWindowTitle(QStringLiteral("Wybór ucznia"));
    setFixedSize(kWidth, kHeight);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(192, 192, 192));
    setPalette(pal);

    auto* prompt = new QLabel(QStringLiteral("Wybierz ucznia z listy lub dopisz nowego:"), this);
    prompt->move(39, 24);

    edit_ = new QLineEdit(store.names().contains(last) ? last : defaultName(folder), this);
    edit_->setGeometry(30, 57, 256, 23);
    edit_->selectAll();
    list_ = new StudentList(this);
    list_->setGeometry(30, 80, 255, 68);
    list_->addItems(store.names());
    // The student already chosen is selected in the list too [obs: work/cmp/e2.png].
    if (const int row = static_cast<int>(store.names().indexOf(last)); row >= 0) list_->setCurrentRow(row);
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
    Help::bind(this, button(QStringLiteral("Pomoc"), 207), QStringLiteral("OkWybUcz"));  // [code 1028:0023, 032d]
    edit_->setFocus();
}

void StudentDialog::accept()
{
    const QString name = edit_->text().trimmed();
    if (name.isEmpty()) {
        // [code 1028:10f5; obs: work/cmp/h1.png]; the original's box has no caption.
        QMessageBox(QMessageBox::NoIcon, windowTitle(), QString::fromUtf8("Musisz podać imię."), QMessageBox::Ok, this)
            .exec();
        edit_->setFocus();
        return;
    }
    student_ = name;
    QDialog::accept();
}

void StudentDialog::removeSelected()
{
    // [code 1028:1be1; obs: work/cmp/e3.png, h3.png]: the first student when none is selected, a
    // question, then the next first student's name, or none, in the field.
    if (list_->count() == 0) return;
    if (list_->currentRow() < 0) list_->setCurrentRow(0);
    const QString name = list_->currentItem()->text();
    QMessageBox box(QMessageBox::Question, QStringLiteral("Pytanie"),
                    QString::fromUtf8("Czy chcesz bezpowrotnie usunąć ucznia %1 wraz z zapisem uzyskanych wyników?").arg(name),
                    QMessageBox::NoButton, this);
    box.setTextFormat(Qt::PlainText);
    QPushButton* yes = box.addButton(QStringLiteral("&Tak"), QMessageBox::YesRole);
    box.setEscapeButton(box.addButton(QStringLiteral("&Nie"), QMessageBox::NoRole));
    box.setDefaultButton(yes);
    box.exec();
    if (box.clickedButton() != yes) return;
    store_.removeStudent(name);
    delete list_->takeItem(list_->currentRow());
    edit_->clear();
    if (list_->count() > 0) {
        list_->setCurrentRow(0);
        edit_->setText(list_->currentItem()->text());
    }
}
