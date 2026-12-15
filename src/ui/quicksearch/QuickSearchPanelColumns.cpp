#include "ui/quicksearch/QuickSearchPanel.h"

#include "ui/quicksearch/SearchResultModel.h"

#include <QAction>
#include <QMenu>
#include <QPoint>
#include <QPushButton>
#include <QStringList>

namespace miaolan {
namespace ui {

void QuickSearchPanel::showColumnsMenu()
{
    if (!m_model || !m_columnsButton) {
        return;
    }
    const QStringList available = SearchResultModel::availableColumns();
    const QStringList current = m_model->columns();

    QMenu menu(this);
    for (const QString &key : available) {
        QAction *action = menu.addAction(SearchResultModel::columnTitle(key));
        action->setCheckable(true);
        action->setChecked(current.contains(key));
        // 至少保留一列，最后一列不可取消。
        action->setEnabled(!(current.size() <= 1 && current.contains(key)));
        connect(action, &QAction::toggled, this, [this, key](bool checked) {
            QStringList columns = m_model->columns();
            if (checked) {
                // 勾选时按 availableColumns() 的固定顺序重新插入。
                const QStringList all = SearchResultModel::availableColumns();
                QStringList ordered;
                for (const QString &candidate : all) {
                    if (candidate == key || columns.contains(candidate)) {
                        ordered.append(candidate);
                    }
                }
                columns = ordered;
            } else {
                columns.removeAll(key);
            }
            if (columns.isEmpty()) {
                return;
            }
            m_model->setColumns(columns);
        });
    }
    menu.exec(m_columnsButton->mapToGlobal(QPoint(0, m_columnsButton->height())));
}

} // namespace ui
} // namespace miaolan
