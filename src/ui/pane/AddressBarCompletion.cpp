#include "ui/pane/AddressBar.h"

#include <QCompleter>
#include <QLineEdit>
#include <QStringListModel>
#include <QAbstractItemModel>

namespace miaolan {
namespace ui {

void AddressBar::setupCompleter()
{
    m_completer = new QCompleter(this);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setFilterMode(Qt::MatchContains);
    m_completer->setCompletionMode(QCompleter::PopupCompletion);
    m_completer->setModel(new QStringListModel(this));
    if (m_edit) {
        m_edit->setCompleter(m_completer);
    }
}

void AddressBar::setCompletionPaths(const QStringList &paths)
{
    if (!m_completer) {
        return;
    }
    auto *model = qobject_cast<QStringListModel *>(m_completer->model());
    if (!model) {
        return;
    }
    QStringList unique;
    for (const QString &item : paths) {
        if (!item.isEmpty() && !unique.contains(item)) {
            unique.append(item);
        }
    }
    model->setStringList(unique);
}

} // namespace ui
} // namespace miaolan
