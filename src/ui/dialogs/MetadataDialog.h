#pragma once

#include <QDialog>
#include <QStringList>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

namespace miaolan {
namespace commands {
class MetadataController;
}
namespace ui {

// 文件标注对话框：为选中的文件设置标签（逗号分隔）、星级（0–5）、颜色与描述；
// 确定后写入元数据库，列表随 metadataChanged 立即刷新前景色与星级徽标。
class MetadataDialog : public QDialog
{
    Q_OBJECT

public:
    MetadataDialog(commands::MetadataController *controller, const QStringList &paths,
                   QWidget *parent = nullptr);

private slots:
    void onAccept();
    void onClear();

private:
    void loadInitialValues();

    commands::MetadataController *m_controller = nullptr;
    QStringList m_paths;
    QLabel *m_targetLabel = nullptr;
    QLineEdit *m_tagsEdit = nullptr;
    QSpinBox *m_ratingSpin = nullptr;
    QComboBox *m_colorCombo = nullptr;
    QComboBox *m_iconCombo = nullptr;
    QPlainTextEdit *m_descriptionEdit = nullptr;
    QPushButton *m_clearButton = nullptr;
};

} // namespace ui
} // namespace miaolan
