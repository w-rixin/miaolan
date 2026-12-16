#pragma once

#include "infra/Checksum.h"

#include <QDialog>
#include <QStringList>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace miaolan {
namespace ui {

// 文件摘要对话框：显示单个文件的 MD5/SHA1/SHA256，支持全部/单项复制，
// 并列出同目录 .md5/.sha1/.sha256 校验文件的比对结果。
class ChecksumDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ChecksumDialog(const QString &path, QWidget *parent = nullptr);

private slots:
    void recompute();
    void copyAll();
    void copyOne(const QString &text);

private:
    void render();

    QString m_path;
    infra::ChecksumValues m_values;
    QVector<infra::SidecarCheck> m_checks;
    QString m_error;
    bool m_ok = false;
    QLabel *m_fileLabel = nullptr;
    QPlainTextEdit *m_text = nullptr;
    QLabel *m_checkLabel = nullptr;
    QPushButton *m_recomputeButton = nullptr;
};

} // namespace ui
} // namespace miaolan
