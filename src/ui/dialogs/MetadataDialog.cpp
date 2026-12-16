#include "ui/dialogs/MetadataDialog.h"

#include "commands/MetadataController.h"
#include "ui/fileview/IconProvider.h"
#include "ui/fileview/MetadataVisuals.h"

#include <QComboBox>
#include <QIcon>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QPair>
#include <QVBoxLayout>
#include <QVariant>

namespace miaolan {
namespace ui {

MetadataDialog::MetadataDialog(commands::MetadataController *controller,
                               const QStringList &paths, QWidget *parent)
    : QDialog(parent), m_controller(controller), m_paths(paths)
{
    setWindowTitle(tr("文件标注与外观"));
    setMinimumWidth(460);

    auto *root = new QVBoxLayout(this);
    m_targetLabel = new QLabel(this);
    m_targetLabel->setWordWrap(true);
    if (m_paths.size() == 1) {
        m_targetLabel->setText(tr("文件：%1").arg(m_paths.first()));
    } else {
        m_targetLabel->setText(tr("将应用到 %1 个文件").arg(m_paths.size()));
    }
    root->addWidget(m_targetLabel);

    auto *form = new QFormLayout();
    m_tagsEdit = new QLineEdit(this);
    m_tagsEdit->setPlaceholderText(tr("多个标签用逗号分隔，例如：合同, 待核对"));
    m_tagsEdit->setClearButtonEnabled(true);
    form->addRow(tr("标签"), m_tagsEdit);

    m_ratingSpin = new QSpinBox(this);
    m_ratingSpin->setRange(0, 5);
    m_ratingSpin->setSuffix(tr(" 星"));
    m_ratingSpin->setSpecialValueText(tr("未评分"));
    form->addRow(tr("星级"), m_ratingSpin);

    m_colorCombo = new QComboBox(this);
    m_colorCombo->addItem(tr("无颜色"), QString());
    const QStringList keys = commands::MetadataController::colorKeys();
    for (const QString &key : keys) {
        m_colorCombo->addItem(metadataColorIcon(key), metadataColorLabel(key), key);
    }
    form->addRow(tr("颜色"), m_colorCombo);

    m_iconCombo = new QComboBox(this);
    m_iconCombo->addItem(folderIcon(), tr("默认文件夹图标"), QString());
    const QList<QPair<QString, QString>> iconOptions = {
        {QStringLiteral("folder-documents"), tr("文档")},
        {QStringLiteral("folder-download"), tr("下载")},
        {QStringLiteral("folder-pictures"), tr("图片")},
        {QStringLiteral("folder-music"), tr("音乐")},
        {QStringLiteral("folder-videos"), tr("视频")},
        {QStringLiteral("folder-favorites"), tr("收藏")},
        {QStringLiteral("folder-important"), tr("重要")},
        {QStringLiteral("folder-publicshare"), tr("共享")},
        {QStringLiteral("folder-templates"), tr("模板")},
        {QStringLiteral("folder-red"), tr("红色")},
        {QStringLiteral("folder-green"), tr("绿色")},
        {QStringLiteral("folder-blue"), tr("蓝色")}};
    for (const QPair<QString, QString> &option : iconOptions) {
        QIcon icon = QIcon::fromTheme(option.first);
        if (icon.isNull()) {
            icon = folderIcon();
        }
        m_iconCombo->addItem(icon, option.second, option.first);
    }
    form->addRow(tr("文件夹图标"), m_iconCombo);

    m_descriptionEdit = new QPlainTextEdit(this);
    m_descriptionEdit->setPlaceholderText(tr("备注说明（可选）"));
    m_descriptionEdit->setFixedHeight(96);
    form->addRow(tr("描述"), m_descriptionEdit);
    root->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_clearButton = buttons->addButton(tr("清除标注"), QDialogButtonBox::DestructiveRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &MetadataDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_clearButton, &QPushButton::clicked, this, &MetadataDialog::onClear);
    root->addWidget(buttons);

    loadInitialValues();
    const bool editable = m_controller != nullptr && !m_paths.isEmpty();
    m_tagsEdit->setEnabled(editable);
    m_ratingSpin->setEnabled(editable);
    m_colorCombo->setEnabled(editable);
    m_iconCombo->setEnabled(editable);
    m_descriptionEdit->setEnabled(editable);
    m_clearButton->setEnabled(editable);
}

void MetadataDialog::loadInitialValues()
{
    if (!m_controller || m_paths.isEmpty()) {
        return;
    }
    const domain::FileMetadata meta = m_controller->metadataFor(m_paths.first());
    m_tagsEdit->setText(meta.tags.join(QStringLiteral(", ")));
    m_ratingSpin->setValue(meta.rating);
    const int colorIndex = m_colorCombo->findData(meta.color);
    m_colorCombo->setCurrentIndex(colorIndex >= 0 ? colorIndex : 0);
    const int iconIndex = m_iconCombo->findData(meta.icon);
    m_iconCombo->setCurrentIndex(iconIndex >= 0 ? iconIndex : 0);
    m_descriptionEdit->setPlainText(meta.description);
}

void MetadataDialog::onAccept()
{
    if (!m_controller || m_paths.isEmpty()) {
        reject();
        return;
    }
    QStringList tags;
    const QStringList rawTags = m_tagsEdit->text().split(
        QRegularExpression(QStringLiteral("[,，;；]")), QString::SkipEmptyParts);
    for (const QString &tag : rawTags) {
        const QString trimmed = tag.trimmed();
        if (!trimmed.isEmpty() && !tags.contains(trimmed)) {
            tags.append(trimmed);
        }
    }
    const QString color = m_colorCombo->currentData().toString();
    const QString icon = m_iconCombo->currentData().toString();
    const QString description = m_descriptionEdit->toPlainText();
    for (const QString &path : m_paths) {
        domain::FileMetadata meta;
        meta.absPath = path;
        meta.tags = tags;
        meta.rating = m_ratingSpin->value();
        meta.color = color;
        meta.description = description;
        meta.icon = icon;
        QString error;
        if (!m_controller->setMetadata(meta, &error)) {
            QMessageBox::warning(this, tr("保存标注失败"),
                                 tr("无法保存 %1：\n%2").arg(path, error));
            return;
        }
    }
    accept();
}

void MetadataDialog::onClear()
{
    if (!m_controller || m_paths.isEmpty()) {
        reject();
        return;
    }
    for (const QString &path : m_paths) {
        QString error;
        if (!m_controller->clearMetadata(path, &error)) {
            QMessageBox::warning(this, tr("清除标注失败"),
                                 tr("无法清除 %1：\n%2").arg(path, error));
            return;
        }
    }
    accept();
}

} // namespace ui
} // namespace miaolan
