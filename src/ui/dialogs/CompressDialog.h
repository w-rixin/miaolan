#pragma once

#include <QDialog>
#include <QString>

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;

namespace miaolan {
namespace ui {

// 压缩对话框：选择格式（zip/7z/tar.gz/tar）、压缩级别与 zip 密码。
class CompressDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CompressDialog(QWidget *parent = nullptr);

    QString format() const;
    int level() const;
    QString password() const;

private slots:
    void onFormatChanged();

private:
    QComboBox *m_formatCombo = nullptr;
    QComboBox *m_levelCombo = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QCheckBox *m_showPassword = nullptr;
    QLabel *m_hintLabel = nullptr;
};

} // namespace ui
} // namespace miaolan
