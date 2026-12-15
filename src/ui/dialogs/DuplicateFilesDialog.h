#pragma once

#include "domain/DuplicateModels.h"

#include <QDialog>
#include <QVector>

class QComboBox;
class QLabel;
class QLineEdit;
class QPoint;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace miaolan {
namespace commands {
class FindToolsController;
}
namespace ui {

// 重复文件查找对话框：指定目录与最小文件大小，后台按「大小分组 → 前 4KB 哈希 → 完整 SHA-256」
// 找出内容相同的文件组，以树形分组展示；双击或右键可定位到文件所在位置。
class DuplicateFilesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DuplicateFilesDialog(commands::FindToolsController *controller,
                                  const QString &initialDirectory, QWidget *parent = nullptr);

    void reject() override;

signals:
    void revealRequested(const QString &absPath);

private slots:
    void onBrowse();
    void onStartClicked();
    void onProgress(quint64 requestId, int scannedFiles, int candidateFiles,
                    const QString &currentPath);
    void onFinished(quint64 requestId,
                    const QVector<miaolan::domain::DuplicateGroup> &groups, int scannedFiles,
                    bool cancelled, qint64 elapsedMs);
    void onFailed(quint64 requestId, const QString &error);
    void onItemDoubleClicked(QTreeWidgetItem *item, int column);
    void onContextMenu(const QPoint &pos);

private:
    void setRunning(bool running);
    QString currentDir() const;

    commands::FindToolsController *m_controller = nullptr;
    QLineEdit *m_dirEdit = nullptr;
    QComboBox *m_sizeCombo = nullptr;
    QPushButton *m_startButton = nullptr;
    QTreeWidget *m_tree = nullptr;
    QLabel *m_summaryLabel = nullptr;
    quint64 m_requestId = 0;
    bool m_running = false;
};

} // namespace ui
} // namespace miaolan
