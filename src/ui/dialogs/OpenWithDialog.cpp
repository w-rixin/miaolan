#include "ui/dialogs/OpenWithDialog.h"

#include <QDialogButtonBox>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

OpenWithDialog::OpenWithDialog(const QList<AppItem> &apps, QWidget *parent)
    : QDialog(parent), m_apps(apps)
{
    setWindowTitle(tr("打开方式"));
    setModal(true);
    resize(360, 420);

    auto *layout = new QVBoxLayout(this);
    m_list = new QListWidget(this);
    for (const AppItem &app : m_apps) {
        const QString text =
            app.note.isEmpty() ? app.name : QStringLiteral("%1  （%2）").arg(app.name, app.note);
        m_list->addItem(text);
    }
    if (m_list->count() > 0) {
        m_list->setCurrentRow(0);
    }
    layout->addWidget(m_list);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
        accept();
    });
}

OpenWithDialog::AppItem OpenWithDialog::selectedApp() const
{
    if (!m_list) {
        return AppItem();
    }
    const int row = m_list->currentRow();
    if (row < 0 || row >= m_apps.size()) {
        return AppItem();
    }
    return m_apps.at(row);
}

} // namespace ui
} // namespace miaolan
