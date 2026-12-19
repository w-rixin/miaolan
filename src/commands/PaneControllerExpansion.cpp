#include "commands/PaneController.h"

#include "commands/ExpansionController.h"
#include "domain/RemoteModels.h"
#include "domain/TabState.h"
#include "services/filesystem/ArchiveNavigator.h"

namespace miaolan {
namespace commands {

// 创建内联展开控制器：子目录加载完成后把展开集合写入当前标签状态并通知 UI 重建。
void PaneController::setupExpansion()
{
    m_expansion = new ExpansionController(m_loader, this);
    connect(m_expansion, &ExpansionController::expansionChanged, this, [this]() {
        activeTabState().expandedPaths = m_expansion->relativeExpandedPaths();
        emit expansionChanged();
    });
}

// 目录重载时同步展开上下文：仅本地真实目录支持内联展开，远程/压缩包伪路径禁用。
void PaneController::syncExpansionForReload(const domain::TabState &tab)
{
    if (!m_expansion) {
        return;
    }
    const bool localDir = !tab.path.isEmpty() && !domain::isRemoteTabPath(tab.path)
                          && !services::ArchiveNavigator::isArchivePath(tab.path);
    m_expansion->setDirectory(localDir ? tab.path : QString());
    if (localDir) {
        m_expansion->restoreExpandedPaths(tab.expandedPaths);
    }
}

} // namespace commands
} // namespace miaolan
