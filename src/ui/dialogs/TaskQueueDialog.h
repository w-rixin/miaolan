#pragma once

#include "domain/FileOperation.h"

#include <QDialog>
#include <QList>

class QLabel;
class QPushButton;
class QTableWidget;

namespace miaolan {
namespace commands {
class FileActions;
}

namespace ui {

// 任务队列对话框：列出正在执行与排队等待中的文件操作任务，
// 支持暂停/继续当前任务、取消所选任务与全部取消；非模态，随队列变化实时刷新。
class TaskQueueDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TaskQueueDialog(commands::FileActions *actions, QWidget *parent = nullptr);

private slots:
    void refresh();
    void onProgress(quint64 taskId, qint64 doneBytes, qint64 totalBytes,
                    const QString &currentFile);
    void onPauseResume();
    void onCancelSelected();
    void onCancelAll();

private:
    quint64 selectedTaskId() const;
    int rowForTask(quint64 taskId) const;
    QString statusText(const domain::OperationTaskInfo &info) const;
    void updateButtons();

    commands::FileActions *m_actions = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QPushButton *m_pauseButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    QPushButton *m_cancelAllButton = nullptr;
    QList<domain::OperationTaskInfo> m_items;
    quint64 m_progressTaskId = 0;
    qint64 m_progressDone = 0;
    qint64 m_progressTotal = 0;
};

} // namespace ui
} // namespace miaolan
