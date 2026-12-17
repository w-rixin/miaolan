#include "ui/preview/PreviewPanel.h"

#include <QHBoxLayout>
#include <QPushButton>

namespace miaolan {
namespace ui {

// 「加载更多」按钮只在仍有未渲染页时显示；点击后由宿主把请求转发给预览控制器。
void PreviewPanel::buildMoreButton(QHBoxLayout *controls)
{
    m_moreButton = new QPushButton(tr("加载更多"), this);
    m_moreButton->setToolTip(tr("继续加载后续页面"));
    controls->addWidget(m_moreButton);
    connect(m_moreButton, &QPushButton::clicked, this, &PreviewPanel::loadMorePages);
    m_moreButton->setVisible(false);
}

void PreviewPanel::updateMoreButton()
{
    if (!m_moreButton) {
        return;
    }
    const bool hasMore = m_preview.kind == domain::PreviewKind::Image
                         && !m_preview.pages.isEmpty()
                         && m_preview.totalPages > m_preview.pages.size();
    m_moreButton->setVisible(hasMore);
    m_moreButton->setEnabled(hasMore && !m_loadingMore);
    m_moreButton->setText(m_loadingMore ? tr("加载中…") : tr("加载更多"));
}

void PreviewPanel::prevPage()
{
    if (m_pageIndex > 0) {
        --m_pageIndex;
        updateImagePixmap();
        updatePageControls();
    }
}

void PreviewPanel::nextPage()
{
    if (m_pageIndex + 1 < m_preview.pages.size()) {
        ++m_pageIndex;
        updateImagePixmap();
        updatePageControls();
    }
}

void PreviewPanel::zoomIn()
{
    m_zoom = qMin(4.0, m_zoom + 0.25);
    updateImagePixmap();
}

void PreviewPanel::zoomOut()
{
    m_zoom = qMax(0.25, m_zoom - 0.25);
    updateImagePixmap();
}

void PreviewPanel::zoomFit()
{
    m_zoom = 1.0;
    updateImagePixmap();
}

void PreviewPanel::loadMorePages()
{
    if (!m_moreButton || !m_moreButton->isEnabled()) {
        return;
    }
    const int first = m_preview.pages.size() + 1;
    if (m_preview.totalPages < first) {
        return;
    }
    const int last = qMin(first + 7, m_preview.totalPages);
    m_loadingMore = true;
    updateMoreButton();
    emit morePagesRequested(first, last);
}

} // namespace ui
} // namespace miaolan
