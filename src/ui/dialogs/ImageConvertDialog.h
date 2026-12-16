#pragma once

#include "domain/ImageConversion.h"

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;

namespace miaolan {
namespace ui {

// 图片格式转换对话框：选择目标格式（PNG/JPEG/BMP）、质量、最长边限制与输出目录，
// 批量转换选中图片并预览输出文件名。
class ImageConvertDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ImageConvertDialog(const QStringList &paths, QWidget *parent = nullptr);

private slots:
    void onBrowseOutput();
    void onConvert();
    void onFormatChanged();
    void updatePreview();

private:
    domain::ImageConvertOptions currentOptions() const;

    QStringList m_sources;
    QStringList m_names;
    QLabel *m_countLabel = nullptr;
    QListWidget *m_previewList = nullptr;
    QComboBox *m_formatCombo = nullptr;
    QSpinBox *m_qualitySpin = nullptr;
    QCheckBox *m_limitCheck = nullptr;
    QSpinBox *m_maxDimensionSpin = nullptr;
    QCheckBox *m_outputDirCheck = nullptr;
    QLineEdit *m_outputDirEdit = nullptr;
    QPushButton *m_browseButton = nullptr;
    QCheckBox *m_overwriteCheck = nullptr;
    QPushButton *m_convertButton = nullptr;
};

} // namespace ui
} // namespace miaolan
