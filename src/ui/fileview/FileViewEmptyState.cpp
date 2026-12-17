#include "ui/fileview/FileView.h"

#include "ui/fileview/EmptyStateWidget.h"
#include "ui/fileview/FileListModel.h"

#include <QResizeEvent>
#include <QStackedWidget>

namespace miaolan {
namespace ui {

void FileView::setupEmptyState()
{
    m_emptyState = new EmptyStateWidget(this);
    m_emptyState->setVisible(false);
    connect(m_model, &FileListModel::modelReset, this, &FileView::onModelReset);
    connect(m_model, &FileListModel::rowsInserted, this, &FileView::onModelReset);
}

void FileView::onModelReset()
{
    if (!m_emptyState || !m_stack) {
        return;
    }
    const bool empty = m_model->rowCount() == 0;
    m_emptyState->setVisible(empty);
    if (empty) {
        m_emptyState->setGeometry(m_stack->geometry());
        m_emptyState->raise();
    }
}

void FileView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_emptyState && m_stack) {
        m_emptyState->setGeometry(m_stack->geometry());
    }
    if (m_fadeOverlay && m_stack) {
        m_fadeOverlay->setGeometry(m_stack->geometry());
    }
}

} // namespace ui
} // miaolan
