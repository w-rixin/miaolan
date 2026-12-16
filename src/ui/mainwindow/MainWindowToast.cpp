#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "commands/WorkspaceController.h"
#include "ui/widgets/ToastWidget.h"

#include <QString>

namespace miaolan {
namespace ui {

void MainWindow::setupToast()
{
    if (!m_workspace || !m_workspace->fileActions()) {
        return;
    }
    commands::FileActions *actions = m_workspace->fileActions();
    connect(actions, &commands::FileActions::taskStarted, this,
            [this](quint64 taskId, const QString &description) {
                m_taskDescriptions.insert(taskId, description);
            });
    connect(actions, &commands::FileActions::taskFinished, this,
            [this](quint64 taskId, bool success, bool cancelled, const QString &error) {
                const QString description = m_taskDescriptions.take(taskId);
                if (cancelled) {
                    return;
                }
                if (success) {
                    QString text = description;
                    if (text.startsWith(QStringLiteral("正在"))) {
                        text.remove(0, 2);
                    }
                    if (text.isEmpty()) {
                        text = tr("操作完成");
                    }
                    showToast(tr("%1 · 完成").arg(text));
                } else {
                    showToast(error.isEmpty() ? tr("操作失败") : tr("操作失败：%1").arg(error));
                }
            });
}

void MainWindow::showToast(const QString &text)
{
    if (!m_toast) {
        m_toast = new ToastWidget(this);
    }
    m_toast->showMessage(text);
}

} // namespace ui
} // namespace miaolan
