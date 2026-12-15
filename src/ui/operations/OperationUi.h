#pragma once

#include <QObject>
#include <QString>
#include <QtGlobal>

class QDialog;
class QLabel;
class QProgressBar;
class QPushButton;
class QWidget;

namespace miaolan {
namespace commands {
class FileActions;
}
namespace ui {

// 文件操作 UI：非模态进度对话框（暂停/继续/取消）、冲突询问框与失败提示。
// 只通过 commands::FileActions 门面与操作引擎交互（UI 不直接依赖服务层）。
class OperationUi : public QObject
{
    Q_OBJECT

public:
    OperationUi(commands::FileActions *actions, QWidget *parentWindow);

private slots:
    void onTaskStarted(quint64 taskId, const QString &description);
    void onProgress(quint64 taskId, qint64 doneBytes, qint64 totalBytes,
                    const QString &currentFile);
    void onPaused(quint64 taskId, bool paused);
    void onConflict(quint64 taskId, const QString &sourcePath, const QString &targetPath);
    void onTaskFinished(quint64 taskId, bool success, bool cancelled, const QString &error);

private:
    void ensureDialog();

    commands::FileActions *m_actions = nullptr;
    QWidget *m_parentWindow = nullptr;
    QDialog *m_dialog = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_detailLabel = nullptr;
    QProgressBar *m_progress = nullptr;
    QPushButton *m_pauseButton = nullptr;
    quint64 m_currentTask = 0;
    bool m_paused = false;
};

} // namespace ui
} // namespace miaolan
