#pragma once

#include "domain/EntryProperties.h"

#include <QDialog>
#include <QList>

class QCheckBox;
class QDateTimeEdit;
class QLineEdit;
class QVBoxLayout;

namespace miaolan {
namespace ui {

// 属性对话框：单个项目显示名称/位置/大小/修改时间/权限/所有者/链接目标；多选显示数量与总大小；
// 同时提供批量修改权限、所有者、属组与修改时间的编辑器。
class PropertiesDialog : public QDialog
{
    Q_OBJECT

public:
    PropertiesDialog(const QList<domain::EntryProperties> &items, QWidget *parent = nullptr);

private slots:
    void applyChanges();

private:
    void buildEditor(QVBoxLayout *root);

    QList<domain::EntryProperties> m_items;
    QCheckBox *m_modeCheck = nullptr;
    QCheckBox *m_permChecks[9] = {nullptr, nullptr, nullptr, nullptr, nullptr,
                                  nullptr, nullptr, nullptr, nullptr};
    QCheckBox *m_ownerCheck = nullptr;
    QLineEdit *m_ownerEdit = nullptr;
    QCheckBox *m_groupCheck = nullptr;
    QLineEdit *m_groupEdit = nullptr;
    QCheckBox *m_timeCheck = nullptr;
    QDateTimeEdit *m_timeEdit = nullptr;
};

} // namespace ui
} // namespace miaolan
