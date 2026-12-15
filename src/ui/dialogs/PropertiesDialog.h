#pragma once

#include "domain/EntryProperties.h"

#include <QDialog>
#include <QList>

namespace miaolan {
namespace ui {

// 属性对话框：单个项目显示名称/位置/大小/修改时间/权限/所有者/链接目标；多选显示数量与总大小。
class PropertiesDialog : public QDialog
{
    Q_OBJECT

public:
    PropertiesDialog(const QList<domain::EntryProperties> &items, QWidget *parent = nullptr);
};

} // namespace ui
} // namespace miaolan
