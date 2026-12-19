#include "ui/pane/PaneWidget.h"

#include "commands/PaneController.h"
#include "domain/FileEntry.h"
#include "domain/TabState.h"
#include "infra/FormatUtils.h"

#include <QLabel>
#include <QSet>

namespace miaolan {
namespace ui {

// 状态栏：显示/共/已选、选中项总大小、可见项总大小、磁盘可用量与标注筛选提示。
// 文件夹大小取后台统计缓存（未统计到则不计入），不从 UI 层做文件 IO。
void PaneWidget::refreshStatus()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    QString text;
    if (!ctrl->loadError().isEmpty()) {
        text = ctrl->loadError();
    } else if (ctrl->isLoading()) {
        text = tr("正在加载…");
    } else {
        const int total = ctrl->entries().size();
        const int shown = ctrl->viewOrder().order.size();
        const int selected = ctrl->selectedCount();
        if (shown != total) {
            text = tr("显示 %1 / 共 %2 项，已选 %3 项").arg(shown).arg(total).arg(selected);
        } else {
            text = tr("共 %1 项，已选 %2 项").arg(total).arg(selected);
        }
        if (ctrl->hasMetadataFilter()) {
            text += tr("  ·  标注筛选中");
        }

        const QList<domain::FileEntry> &entries = ctrl->entries();
        // 选中项大小合计（文件夹取缓存）；未选中时统计当前可见项总大小。
        QSet<QString> selectedSet;
        const QStringList &selectedNames = ctrl->selectedNames();
        for (const QString &name : selectedNames) {
            selectedSet.insert(name);
        }
        const bool useSelection = selected > 0;
        qint64 bytes = 0;
        bool hasSize = false;
        if (useSelection) {
            for (const domain::FileEntry &entry : entries) {
                if (!selectedSet.contains(entry.name)) {
                    continue;
                }
                if (!entry.isDir) {
                    bytes += entry.size;
                    hasSize = true;
                } else {
                    const qint64 dirSize = ctrl->cachedFolderSize(entry.name);
                    if (dirSize >= 0) {
                        bytes += dirSize;
                        hasSize = true;
                    }
                }
            }
        } else {
            // 可见项（按视图顺序的 entryIndex）总大小，避免把被筛选隐藏的项算进来。
            const QVector<int> &order = ctrl->viewOrder().order;
            for (int index : order) {
                if (index < 0 || index >= entries.size()) {
                    continue;
                }
                const domain::FileEntry &entry = entries.at(index);
                if (!entry.isDir) {
                    bytes += entry.size;
                    hasSize = true;
                } else {
                    const qint64 dirSize = ctrl->cachedFolderSize(entry.name);
                    if (dirSize >= 0) {
                        bytes += dirSize;
                        hasSize = true;
                    }
                }
            }
        }
        if (hasSize) {
            text += useSelection ? tr("（选中 %1）").arg(infra::formatByteSize(bytes))
                                 : tr("（合计 %1）").arg(infra::formatByteSize(bytes));
        }
    }
    if (ctrl->isRemoteTab()) {
        text = tr("远程 · %1").arg(text);
    }
    const qint64 available = ctrl->availableBytes();
    if (available >= 0) {
        text += tr("  ·  可用 %1").arg(infra::formatByteSize(available));
    }
    m_statusLabel->setText(text);
}

} // namespace ui
} // namespace miaolan
