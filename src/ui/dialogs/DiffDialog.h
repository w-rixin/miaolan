#pragma once

#include <QDialog>
#include <QStringList>

namespace miaolan {
namespace ui {

// 文件对比对话框：左右两个文本文件逐行比较，差异行着色，显示命中统计。
// 由命令层读入左右文本行后注入；本对话框只做 diff 计算与渲染（domain 纯计算）。
class DiffDialog : public QDialog
{
    Q_OBJECT

public:
    DiffDialog(const QString &leftPath, const QString &rightPath, const QStringList &leftLines,
               const QStringList &rightLines, QWidget *parent = nullptr);

private:
    static QString displayName(const QString &path);

    QString m_leftPath;
    QString m_rightPath;
    QStringList m_leftLines;
    QStringList m_rightLines;
};

} // namespace ui
} // namespace miaolan
