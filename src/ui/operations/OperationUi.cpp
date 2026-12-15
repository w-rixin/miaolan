#include "ui/operations/OperationUi.h"

#include "commands/FileActions.h"
#include "infra/FormatUtils.h"
#include "infra/PathUtils.h"
#include "ui/dialogs/ConflictDialog.h"

#include <QDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

OperationUi::OperationUi(commands::FileActions *actions, QWidget *parentWindow)
    : QObject(parentWindow), m_actions(actions), m_parentWindow(parentWindow)
{
    if (!m_actions) {
        return;
    }
    connect(m_actions, &commands::FileActions::taskStarted, this, &OperationUi::onTaskStarted);
    connect(m_actions, &commands::FileActions::progressChanged, this, &OperationUi::onProgress);
    connect(m_actions, &commands::FileActions::pausedChanged, this, &OperationUi::onPaused);
    connect(m_actions, &commands::FileActions::conflictDetected, this, &OperationUi::onConflict);
    connect(m_actions, &commands::FileActions::taskFinished, this, &OperationUi::onTaskFinished);
}

void OperationUi::ensureDialog()
{
    if (m_dialog) {
        return;
    }
    m_dialog = new QDialog(m_parentWindow);
    m_dialog->setWindowTitle(tr("文件操作"));
    m_dialog->setModal(false);
    m_dialog->resize(480, 160);
    auto *layout = new QVBoxLayout(m_dialog);
    m_titleLabel = new QLabel(m_dialog);
    QFont boldFont = m_titleLabel->font();
    boldFont.setBold(true);
    m_titleLabel->setFont(boldFont);
    layout->addWidget(m_titleLabel);
    m_detailLabel = new QLabel(m_dialog);
    m_detailLabel->setTextFormat(Qt::PlainText);
    layout->addWidget(m_detailLabel);
    m_progress = new QProgressBar(m_dialog);
    m_progress->setRange(0, 1000);
    m_progress->setValue(0);
    layout->addWidget(m_progress);
    auto *buttons = new QHBoxLayout();
    buttons->addStretch();
    m_pauseButton = new QPushButton(tr("暂停"), m_dialog);
    auto *cancelButton = new QPushButton(tr("取消"), m_dialog);
    buttons->addWidget(m_pauseButton);
    buttons->addWidget(cancelButton);
    layout->addLayout(buttons);

    connect(m_pauseButton, &QPushButton::clicked, this, [this]() {
        if (!m_actions || m_currentTask == 0) {
            return;
        }
        if (m_paused) {
            m_actions->resumeTask(m_currentTask);
        } else {
            m_actions->pauseTask(m_currentTask);
        }
    });
    connect(cancelButton, &QPushButton::clicked, this, [this]() {
        if (m_actions && m_currentTask != 0) {
            m_actions->cancelTask(m_currentTask);
        }
    });
}

void OperationUi::onTaskStarted(quint64 taskId, const QString &description)
{
    ensureDialog();
    m_currentTask = taskId;
    m_paused = false;
    m_titleLabel->setText(description);
    m_detailLabel->clear();
    m_progress->setRange(0, 1000);
    m_progress->setValue(0);
    m_pauseButton->setText(tr("暂停"));
    m_pauseButton->setEnabled(true);
    m_dialog->show();
    m_dialog->raise();
}

void OperationUi::onProgress(quint64 taskId, qint64 doneBytes, qint64 totalBytes,
                             const QString &currentFile)
{
    if (taskId != m_currentTask || !m_progress) {
        return;
    }
    if (totalBytes > 0) {
        const double ratio = static_cast<double>(doneBytes) / static_cast<double>(totalBytes);
        m_progress->setRange(0, 1000);
        m_progress->setValue(qBound(0, static_cast<int>(ratio * 1000.0), 1000));
        m_detailLabel->setText(tr("%1  |  %2 / %3")
                                   .arg(path::displayName(currentFile),
                                        infra::formatByteSize(doneBytes),
                                        infra::formatByteSize(totalBytes)));
    } else {
        m_progress->setRange(0, 0);
        m_detailLabel->setText(path::displayName(currentFile));
    }
}

void OperationUi::onPaused(quint64 taskId, bool paused)
{
    if (taskId != m_currentTask || !m_pauseButton) {
        return;
    }
    m_paused = paused;
    m_pauseButton->setText(paused ? tr("继续") : tr("暂停"));
}

void OperationUi::onConflict(quint64 taskId, const QString &sourcePath,
                             const QString &targetPath)
{
    ConflictDialog dialog(sourcePath, targetPath, m_parentWindow);
    dialog.exec();
    if (m_actions) {
        m_actions->resolveConflict(taskId, dialog.choice(), dialog.applyToAll());
    }
}

void OperationUi::onTaskFinished(quint64 taskId, bool success, bool cancelled,
                                 const QString &error)
{
    if (!success && !cancelled && !error.isEmpty()) {
        QMessageBox::warning(m_parentWindow, tr("操作失败"), error);
    }
    if (taskId != m_currentTask) {
        return;
    }
    QTimer::singleShot(0, this, [this]() {
        if (m_dialog && m_actions && !m_actions->isBusy()) {
            m_dialog->hide();
        }
    });
}

} // namespace ui
} // namespace miaolan
