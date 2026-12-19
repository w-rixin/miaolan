#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace miaolan {
namespace ui {

// 轻量文本编辑器对话框：F4 原地编辑txt/md/脚本等文本文件。
// 构造时由 MainWindow 通过命令层读入文本注入；保存时回写并通知外部刷新。
class TextEditorDialog : public QDialog
{
    Q_OBJECT

public:
    TextEditorDialog(const QString &path, const QString &displayName, const QString &text,
                     bool hadBom, QWidget *parent = nullptr);

    // true 表示用户点击了保存并成功写回。
    bool saved() const { return m_saved; }
    // 保存时写回的路径（由 MainWindow 刷新所在目录）。
    QString savedPath() const { return m_savedPath; }

private slots:
    void save();
    void onTextChanged();

private:
    QString m_path;
    bool m_hadBom = false;
    bool m_saved = false;
    QString m_savedPath;
    QPlainTextEdit *m_edit = nullptr;
    QPushButton *m_saveButton = nullptr;
    QLabel *m_status = nullptr;
};

} // namespace ui
} // namespace miaolan
