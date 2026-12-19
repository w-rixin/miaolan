#pragma once

#include <QDialog>
#include <QString>

class QRadioButton;
class QComboBox;
class QLineEdit;

namespace miaolan {
namespace ui {

// 标注筛选对话框：按星标/颜色/标签过滤当前文件列表；结果与输入由调用方读取并设置到面板。
class MetadataFilterDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MetadataFilterDialog(bool starOnly, const QString &color, const QString &tag,
                                  QWidget *parent = nullptr);

    bool starOnly() const;
    QString color() const;
    QString tag() const;

private:
    QRadioButton *m_all = nullptr;
    QRadioButton *m_star = nullptr;
    QRadioButton *m_color = nullptr;
    QRadioButton *m_tag = nullptr;
    QComboBox *m_colorCombo = nullptr;
    QLineEdit *m_tagEdit = nullptr;
};

} // namespace ui
} // namespace miaolan
