#include "ui/pane/PaneWidget.h"

#include "ui/fileview/FileView.h"

namespace miaolan {
namespace ui {

void PaneWidget::applyViewAppearance(int rowHeight, int iconSide)
{
    if (m_fileView) {
        m_fileView->applyViewAppearance(rowHeight, iconSide);
    }
}

void PaneWidget::setNavigateFade(bool enabled)
{
    if (m_fileView) {
        m_fileView->setNavigateFade(enabled);
    }
}

} // namespace ui
} // miaolan
