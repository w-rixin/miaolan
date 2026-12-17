#include "ui/fileview/FileView.h"

#include "ui/fileview/IconGridDelegate.h"

#include <QHeaderView>
#include <QListView>
#include <QStackedWidget>
#include <QTableView>

namespace miaolan {
namespace ui {

void FileView::applyViewAppearance(int rowHeight, int iconSide)
{
    if (m_details) {
        m_details->verticalHeader()->setDefaultSectionSize(rowHeight);
        m_details->setIconSize(QSize(16, 16));
    }
    if (!m_icons) {
        return;
    }
    if (iconSide <= 0) {
        iconSide = 48;
    }
    m_icons->setIconSize(QSize(iconSide, iconSide));
    const QSize cell = IconGridDelegate::cellSizeForIconSide(iconSide);
    m_icons->setGridSize(cell);
    if (m_iconDelegate) {
        m_iconDelegate->setCellSize(cell);
    }
    // setGridSize/setIconSize 已使视图重新布局；此处无需手动触发受保护的布局刷新。
}

} // namespace ui
} // miaolan
