#pragma once

#include "domain/FileOperation.h"

#include <QDialog>
#include <QList>

class QLabel;
class QTableWidget;
class QPushButton;

namespace miaolan {
namespace commands {
class FileActions;
}

namespace ui {

// 操作历史：查看已完成/失败的任务，支持重试与清空。
class OperationHistoryDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OperationHistoryDialog(commands::FileActions *actions, QWidget *parent = nullptr);

private slots:
    void refresh();
    void retrySelected();
    void clearAll();

private:
    int selectedIndex() const;

    commands::FileActions *m_actions = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QPushButton *m_retryButton = nullptr;
    QPushButton *m_clearButton = nullptr;
    QList<domain::OperationRecord> m_items;
};

} // namespace ui
} // namespace miaolan
