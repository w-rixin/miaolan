#pragma once

#include <QDialog>
#include <QStringList>

class QComboBox;
class QLabel;
class QLineEdit;
class QRadioButton;

namespace miaolan {
namespace ui {

// 「刻录」对话框：把选中项目制作成 ISO 镜像或直接刻录到光驱（调用 xorriso / genisoimage）。
class BurnDialog : public QDialog
{
    Q_OBJECT

public:
    BurnDialog(const QStringList &paths, const QString &destDir, QWidget *parent = nullptr);

private slots:
    void onAccept();
    void updateMode();

private:
    QStringList m_paths;
    QString m_destDir;
    QRadioButton *m_isoRadio = nullptr;
    QRadioButton *m_discRadio = nullptr;
    QComboBox *m_driveCombo = nullptr;
    QLineEdit *m_labelEdit = nullptr;
    QLabel *m_hintLabel = nullptr;
};

} // namespace ui
} // namespace miaolan
