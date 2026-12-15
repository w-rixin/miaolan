#pragma once

#include "domain/Rename.h"

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace miaolan {
namespace commands {
class FileActions;
}
namespace ui {

// 批量重命名对话框：模板 + 正则替换 + 计数器，实时预览与冲突检测，仅当计划可执行时允许确认。
class BatchRenameDialog : public QDialog
{
    Q_OBJECT

public:
    BatchRenameDialog(commands::FileActions *actions, const QStringList &sourcePaths,
                      const QStringList &existingNames, QWidget *parent = nullptr);

private slots:
    void refreshPreview();
    void applyAndAccept();

private:
    domain::RenameRule currentRule() const;

    commands::FileActions *m_actions = nullptr;
    QStringList m_sourcePaths;
    QStringList m_existingNames;
    QStringList m_newNames;
    QLineEdit *m_templateEdit = nullptr;
    QCheckBox *m_regexCheck = nullptr;
    QLineEdit *m_patternEdit = nullptr;
    QLineEdit *m_replaceEdit = nullptr;
    QCheckBox *m_caseCheck = nullptr;
    QSpinBox *m_startSpin = nullptr;
    QSpinBox *m_stepSpin = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_summary = nullptr;
    QPushButton *m_okButton = nullptr;
};

} // namespace ui
} // namespace miaolan
