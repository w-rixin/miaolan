#pragma once

#include "domain/SearchModels.h"

#include <QDialog>
#include <QVector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QModelIndex;
class QPoint;
class QPushButton;
class QTableView;

namespace miaolan {
namespace commands {
class FindToolsController;
}
namespace ui {

class SearchResultModel;

// 递归查找对话框：指定目录 + 名称模式（子串/通配符/正则）+ 类型筛选，后台流式返回结果；
// 双击打开，右键可打开所在位置或复制路径，关闭时自动取消任务。
class RecursiveFindDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RecursiveFindDialog(commands::FindToolsController *controller,
                                 const QString &initialDirectory, QWidget *parent = nullptr);

    void reject() override;

signals:
    void openRequested(const QString &absPath);
    void revealRequested(const QString &absPath);

private slots:
    void onBrowse();
    void onStartClicked();
    void onBatch(quint64 requestId,
                 const QVector<miaolan::domain::SearchResult> &results, int scanned, int matched);
    void onFinished(quint64 requestId, int matched, bool cancelled, bool truncated,
                    qint64 elapsedMs);
    void onFailed(quint64 requestId, const QString &error);
    void onDoubleClicked(const QModelIndex &index);
    void onContextMenu(const QPoint &pos);

private:
    void setRunning(bool running);
    QString currentDir() const;

    commands::FindToolsController *m_controller = nullptr;
    QLineEdit *m_dirEdit = nullptr;
    QLineEdit *m_patternEdit = nullptr;
    QCheckBox *m_regexCheck = nullptr;
    QCheckBox *m_caseCheck = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QPushButton *m_startButton = nullptr;
    QTableView *m_table = nullptr;
    SearchResultModel *m_model = nullptr;
    QLabel *m_summaryLabel = nullptr;
    quint64 m_requestId = 0;
    bool m_running = false;
    int m_lastScanned = 0;
};

} // namespace ui
} // namespace miaolan
