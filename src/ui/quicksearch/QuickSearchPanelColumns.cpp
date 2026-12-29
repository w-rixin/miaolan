#include "ui/quicksearch/QuickSearchPanel.h"

#include "ui/quicksearch/SearchResultModel.h"

#include <QAction>
#include <QList>
#include <QMenu>
#include <QPoint>
#include <QPushButton>
#include <QStringList>
#include <QSplitter>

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

void QuickSearchPanel::applyInitialSplitterSizes()
{
    // 首次显示时按实际窗口宽度分配：预览窗约占 30%（240~380），
    // 余下空间留给结果表，避免固定 720/300 在小屏上把名称列压扁。
    if (!m_splitter || !m_previewPanel) {
        return;
    }
    const int total = m_splitter->width();
    if (total <= 0) {
        return;
    }
    const int preview =
        qBound(qMax(240, m_previewPanel->minimumWidth()), total * 3 / 10, 380);
    m_splitter->setSizes(QList<int>{qMax(240, total - preview), preview});
}

} // namespace ui
} // namespace miaolan
