#pragma once

#include "domain/SyncModels.h"

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace miaolan {
namespace commands {
class SyncController;
}
namespace ui {

// 双栏目录比较与同步对话框：选择左右目录 → 比较差异 → 勾选动作（左→右 / 右→左 / 不处理）→
// 保存/导入同步计划 → 确认后加入操作队列执行。默认建议动作可被逐项取消。
class SyncDialog : public QDialog
{
    Q_OBJECT

public:
    SyncDialog(commands::SyncController *controller, const QString &leftRoot,
               const QString &rightRoot, QWidget *parent = nullptr);

private slots:
    void onBrowseLeft();
    void onBrowseRight();
    void onCompare();
    void onRefresh();
    void onSetCopyRight();
    void onSetCopyLeft();
    void onSetNone();
    void onSavePlan();
    void onLoadPlan();
    void onExecute();

private:
    void fillTable();
    void updateSummary();
    QStringList selectedPaths() const;
    QString sideText(bool exists, bool isDir, qint64 size, qint64 modifiedSecs) const;
    void applyActionToSelection(domain::SyncAction action);

    commands::SyncController *m_controller = nullptr;
    QLineEdit *m_leftEdit = nullptr;
    QLineEdit *m_rightEdit = nullptr;
    QCheckBox *m_recursiveCheck = nullptr;
    QCheckBox *m_hiddenCheck = nullptr;
    QCheckBox *m_onlyDiffCheck = nullptr;
    QTreeWidget *m_tree = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QPushButton *m_copyRightButton = nullptr;
    QPushButton *m_copyLeftButton = nullptr;
    QPushButton *m_noneButton = nullptr;
    QPushButton *m_savePlanButton = nullptr;
    QPushButton *m_executeButton = nullptr;
};

} // namespace ui
} // namespace miaolan
