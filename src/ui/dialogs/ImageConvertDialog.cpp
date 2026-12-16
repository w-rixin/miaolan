#include "ui/dialogs/ImageConvertDialog.h"

#include "commands/FileActions.h"
#include "infra/PathUtils.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

ImageConvertDialog::ImageConvertDialog(const QStringList &paths, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("图片格式转换"));
    setModal(true);
    resize(640, 540);

    for (const QString &item : paths) {
        const QString name = path::displayName(item);
        if (domain::isConvertibleImageName(name)) {
            m_sources.append(item);
            m_names.append(name);
        }
    }

    auto *root = new QVBoxLayout(this);
    auto *header = new QLabel(this);
    if (m_sources.isEmpty()) {
        header->setText(tr("选中的项目中没有可转换的图片（支持 PNG、JPEG、BMP、GIF、WebP、TIFF 等）。"));
    } else {
        header->setText(tr("已选择 %1 张图片，转换后的文件不会覆盖源图片（同名文件默认跳过）。")
                            .arg(m_sources.size()));
    }
    header->setWordWrap(true);
    root->addWidget(header);

    auto *form = new QFormLayout();
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_formatCombo = new QComboBox(this);
    m_formatCombo->addItem(tr("PNG（无损，适合图标/截图）"), static_cast<int>(domain::ImageFormat::Png));
    m_formatCombo->addItem(tr("JPEG（有损压缩，适合照片）"), static_cast<int>(domain::ImageFormat::Jpeg));
    m_formatCombo->addItem(tr("BMP（无压缩位图）"), static_cast<int>(domain::ImageFormat::Bmp));
    form->addRow(tr("目标格式："), m_formatCombo);

    m_qualitySpin = new QSpinBox(this);
    m_qualitySpin->setRange(1, 100);
    m_qualitySpin->setValue(90);
    m_qualitySpin->setSuffix(QStringLiteral(" %"));
    m_qualitySpin->setToolTip(tr("仅对 JPEG 生效，数值越大画质越好、文件越大"));
    form->addRow(tr("图片质量："), m_qualitySpin);

    auto *sizeRow = new QHBoxLayout();
    m_limitCheck = new QCheckBox(tr("限制最长边"), this);
    m_maxDimensionSpin = new QSpinBox(this);
    m_maxDimensionSpin->setRange(16, 16384);
    m_maxDimensionSpin->setValue(1920);
    m_maxDimensionSpin->setSuffix(tr(" 像素"));
    m_maxDimensionSpin->setEnabled(false);
    sizeRow->addWidget(m_limitCheck);
    sizeRow->addWidget(m_maxDimensionSpin);
    sizeRow->addStretch(1);
    form->addRow(tr("缩放："), sizeRow);

    auto *dirRow = new QHBoxLayout();
    m_outputDirCheck = new QCheckBox(tr("输出到指定文件夹"), this);
    m_outputDirEdit = new QLineEdit(this);
    m_outputDirEdit->setPlaceholderText(tr("默认输出到各图片所在目录"));
    m_outputDirEdit->setEnabled(false);
    m_browseButton = new QPushButton(tr("浏览…"), this);
    m_browseButton->setEnabled(false);
    dirRow->addWidget(m_outputDirCheck);
    dirRow->addWidget(m_outputDirEdit, 1);
    dirRow->addWidget(m_browseButton);
    form->addRow(tr("输出位置："), dirRow);

    m_overwriteCheck = new QCheckBox(tr("覆盖目标位置已存在的同名文件"), this);
    form->addRow(QString(), m_overwriteCheck);
    root->addLayout(form);

    auto *previewLabel = new QLabel(tr("输出文件名预览："), this);
    root->addWidget(previewLabel);
    m_previewList = new QListWidget(this);
    m_previewList->setSelectionMode(QAbstractItemView::NoSelection);
    m_previewList->setFocusPolicy(Qt::NoFocus);
    root->addWidget(m_previewList, 1);

    m_countLabel = new QLabel(this);
    m_countLabel->setWordWrap(true);
    root->addWidget(m_countLabel);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_convertButton = buttons->addButton(tr("转换"), QDialogButtonBox::AcceptRole);
    m_convertButton->setEnabled(!m_sources.isEmpty());
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_convertButton, &QPushButton::clicked, this, &ImageConvertDialog::onConvert);
    root->addWidget(buttons);

    connect(m_formatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &ImageConvertDialog::onFormatChanged);
    connect(m_limitCheck, &QCheckBox::toggled, m_maxDimensionSpin, &QWidget::setEnabled);
    connect(m_limitCheck, &QCheckBox::toggled, this, &ImageConvertDialog::updatePreview);
    connect(m_maxDimensionSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &ImageConvertDialog::updatePreview);
    connect(m_outputDirCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_outputDirEdit->setEnabled(on);
        m_browseButton->setEnabled(on);
        if (on && m_outputDirEdit->text().trimmed().isEmpty() && !m_sources.isEmpty()) {
            const QString first = m_sources.first();
            const QString dir = first.left(first.lastIndexOf(QLatin1Char('/')));
            if (!dir.isEmpty()) {
                m_outputDirEdit->setText(dir);
            }
        }
    });
    connect(m_browseButton, &QPushButton::clicked, this, &ImageConvertDialog::onBrowseOutput);

    onFormatChanged();
}

void ImageConvertDialog::onFormatChanged()
{
    const auto format = static_cast<domain::ImageFormat>(m_formatCombo->currentData().toInt());
    m_qualitySpin->setEnabled(format == domain::ImageFormat::Jpeg);
    updatePreview();
}

void ImageConvertDialog::updatePreview()
{
    m_previewList->clear();
    if (m_sources.isEmpty()) {
        m_countLabel->setText(tr("没有可转换的图片。"));
        return;
    }
    const auto format = static_cast<domain::ImageFormat>(m_formatCombo->currentData().toInt());
    for (const QString &name : m_names) {
        const QString outName = domain::imageOutputName(name, format);
        m_previewList->addItem(QStringLiteral("%1  →  %2").arg(name, outName));
    }
    if (m_limitCheck->isChecked()) {
        m_countLabel->setText(tr("将 %1 张图片转换为 %2，最长边不超过 %3 像素。")
                                  .arg(m_sources.size())
                                  .arg(domain::imageFormatTitle(format))
                                  .arg(m_maxDimensionSpin->value()));
    } else {
        m_countLabel->setText(tr("将 %1 张图片转换为 %2，保持原始尺寸。")
                                  .arg(m_sources.size())
                                  .arg(domain::imageFormatTitle(format)));
    }
}

domain::ImageConvertOptions ImageConvertDialog::currentOptions() const
{
    domain::ImageConvertOptions options;
    options.format = static_cast<domain::ImageFormat>(m_formatCombo->currentData().toInt());
    options.quality = m_qualitySpin->value();
    options.maxDimension = m_limitCheck->isChecked() ? m_maxDimensionSpin->value() : 0;
    if (m_outputDirCheck->isChecked()) {
        options.outputDir = m_outputDirEdit->text().trimmed();
    }
    options.overwrite = m_overwriteCheck->isChecked();
    return options;
}

void ImageConvertDialog::onBrowseOutput()
{
    const QString start = m_outputDirEdit->text().trimmed();
    const QString dir = QFileDialog::getExistingDirectory(this, tr("选择输出文件夹"), start);
    if (!dir.isEmpty()) {
        m_outputDirEdit->setText(dir);
    }
}

void ImageConvertDialog::onConvert()
{
    if (m_sources.isEmpty()) {
        return;
    }
    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool started = commands::FileActions::convertImages(
        m_sources, currentOptions(), &succeeded, &failed, &firstError, &error);
    QApplication::restoreOverrideCursor();
    if (!started) {
        QMessageBox::warning(this, tr("图片格式转换"),
                             error.isEmpty() ? tr("无法开始转换。") : error);
        return;
    }
    if (failed == 0) {
        QMessageBox::information(this, tr("图片格式转换"),
                                 tr("已成功转换 %1 张图片。").arg(succeeded));
    } else if (succeeded == 0) {
        QMessageBox::warning(this, tr("图片格式转换"), tr("转换失败：%1").arg(firstError));
    } else {
        QMessageBox::information(this, tr("图片格式转换"),
                                 tr("已成功转换 %1 张图片，%2 张失败：%3")
                                     .arg(succeeded)
                                     .arg(failed)
                                     .arg(firstError));
    }
    if (succeeded > 0) {
        accept();
    }
}

} // namespace ui
} // namespace miaolan
