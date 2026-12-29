#include "ui/pane/PaneWidget.h"

#include "commands/PaneController.h"
#include "commands/PreviewController.h"
#include "commands/WorkspaceController.h"
#include "ui/preview/PreviewPanel.h"

#include <QSplitter>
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
        // 预览面板默认占当前面板内容区的一半宽度。
        QTimer::singleShot(0, this, [this]() {
            if (!m_splitter) {
                return;
            }
            int total = m_splitter->width();
            if (total <= 0) {
                total = m_splitter->sizeHint().width();
            }
            const int minPreview = m_previewPanel->minimumWidth();
            // 不按固定 900 强设 sizes，否则小屏/双栏下会把主窗口撑出屏幕。
            const int half = qBound(minPreview, total / 2,
                                    qMax(minPreview, total - 160));
            m_splitter->setSizes(QList<int>{qMax(120, total - half), half});
        });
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
