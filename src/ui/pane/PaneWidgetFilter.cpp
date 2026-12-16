#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "ui/fileview/FileView.h"

#include <QLineEdit>

namespace miaolan {
namespace ui {

void PaneWidget::focusFilter()
{
    m_filterEdit->setFocus();
    m_filterEdit->selectAll();
}

bool PaneWidget::beginInlineRename()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl || ctrl->isRemoteTab()) {
        return false;
    }
    if (commands::FileActions::isArchivePseudoPath(ctrl->currentTab().path)) {
        return false;
    }
    const QStringList selected = ctrl->selectedNames();
    if (selected.size() != 1) {
        return false;
    }
    return m_fileView->beginRenameByName(selected.first());
}

} // namespace ui
} // namespace miaolan
