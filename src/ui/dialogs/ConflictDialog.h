#pragma once

#include "domain/FileOperation.h"

#include <QDialog>

class QCheckBox;

namespace miaolan {
namespace ui {

// 目标已存在时的冲突处理对话框：覆盖 / 跳过 / 保留两者（重命名），可选应用到全部后续冲突。
class ConflictDialog : public QDialog
{
    Q_OBJECT

public:
    ConflictDialog(const QString &sourcePath, const QString &targetPath,
                   QWidget *parent = nullptr);

    domain::ConflictChoice choice() const { return m_choice; }
    bool applyToAll() const;

private:
    domain::ConflictChoice m_choice = domain::ConflictChoice::Skip;
    QCheckBox *m_applyAll = nullptr;
};

} // namespace ui
} // namespace miaolan
