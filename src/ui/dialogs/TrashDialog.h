#pragma once

#include <QDialog>
#include <QVector>

#include "domain/TrashEntry.h"

class QLabel;
class QPushButton;
class QTableWidget;

namespace miaolan {
namespace commands {
class TrashController;
}

namespace ui {

// 回收站管理对话框：列出已删除项目，支持还原、永久删除与清空。
class TrashDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrashDialog(commands::TrashController *controller, QWidget *parent = nullptr);

private slots:
    void restoreSelected();
    void deleteSelected();
    void emptyAll();
    void refresh();

private:
    QString selectedInfoPath() const;

    commands::TrashController *m_controller = nullptr;
    QVector<domain::TrashEntry> m_entries;
    QTableWidget *m_table = nullptr;
    QLabel *m_summary = nullptr;
    QPushButton *m_restoreButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QPushButton *m_emptyButton = nullptr;
};

} // namespace ui
} // namespace miaolan
