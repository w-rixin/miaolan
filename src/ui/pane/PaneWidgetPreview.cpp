#include "ui/pane/PaneWidget.h"

#include "commands/PaneController.h"
#include "commands/PreviewController.h"
#include "commands/WorkspaceController.h"
#include "ui/preview/PreviewPanel.h"

#include <QTimer>

namespace miaolan {
namespace ui {

void PaneWidget::setPreviewVisible(bool visible)
{
    m_previewVisible = visible;
    if (m_previewPanel) {
        m_previewPanel->setVisible(visible);
    }
    if (visible) {
        schedulePreviewUpdate();
    }
}

void PaneWidget::schedulePreviewUpdate()
{
    if (!m_previewVisible || !m_previewTimer) {
        return;
    }
    m_previewTimer->start();
}

void PaneWidget::onPreviewTimerTimeout()
{
    commands::PreviewController *preview =
        m_workspace ? m_workspace->previewController(m_paneIndex) : nullptr;
    commands::PaneController *ctrl = controller();
    if (!preview || !ctrl) {
        return;
    }
    if (ctrl->isRemoteTab()) {
        preview->clear();
        return;
    }
    const QStringList paths = ctrl->selectedPaths();
    if (paths.size() != 1) {
        preview->clear();
        return;
    }
    preview->requestPreview(paths.first());
}

void PaneWidget::onPreviewUpdated(quint64 sequence, const domain::PreviewData &preview)
{
    Q_UNUSED(sequence);
    if (!m_previewPanel) {
        return;
    }
    if (preview.kind == domain::PreviewKind::Empty && preview.title.isEmpty()) {
        m_previewPanel->clear();
        return;
    }
    m_previewPanel->setPreview(preview);
}

} // namespace ui
} // namespace miaolan
