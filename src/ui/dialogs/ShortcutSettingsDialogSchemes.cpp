#include "ui/dialogs/ShortcutSettingsDialog.h"

#include "commands/ShortcutController.h"
#include "commands/ShortcutPresets.h"

#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QVector>

namespace miaolan {
namespace ui {

void ShortcutSettingsDialog::buildSchemeRow(QVBoxLayout *layout)
{
    auto *row = new QHBoxLayout();
    row->addWidget(new QLabel(tr("快捷键方案："), this));
    m_schemeCombo = new QComboBox(this);
    m_schemeCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    row->addWidget(m_schemeCombo, 1);
    m_applySchemeButton = new QPushButton(tr("应用方案"), this);
    m_applySchemeButton->setToolTip(tr("用所选方案替换当前快捷键覆盖"));
    row->addWidget(m_applySchemeButton);
    m_saveSchemeButton = new QPushButton(tr("另存为…"), this);
    m_saveSchemeButton->setToolTip(tr("把当前快捷键覆盖保存为命名方案"));
    row->addWidget(m_saveSchemeButton);
    m_removeSchemeButton = new QPushButton(tr("删除方案"), this);
    row->addWidget(m_removeSchemeButton);
    layout->addLayout(row);

    connect(m_applySchemeButton, &QPushButton::clicked, this,
            &ShortcutSettingsDialog::onApplyScheme);
    connect(m_saveSchemeButton, &QPushButton::clicked, this,
            &ShortcutSettingsDialog::onSaveScheme);
    connect(m_removeSchemeButton, &QPushButton::clicked, this,
            &ShortcutSettingsDialog::onRemoveScheme);
}

QString ShortcutSettingsDialog::currentSchemeId() const
{
    return m_schemeCombo ? m_schemeCombo->currentData().toString() : QString();
}

void ShortcutSettingsDialog::reloadSchemeCombo()
{
    if (!m_schemeCombo || !m_controller) {
        return;
    }
    const QString activeId = m_controller->activePresetId();
    const QSignalBlocker blocker(m_schemeCombo);
    m_schemeCombo->clear();
    m_schemeCombo->addItem(tr("（自定义）"), QString());
    m_schemeCombo->setItemData(0, tr("未套用预置方案，按当前自定义快捷键生效"),
                               Qt::ToolTipRole);
    int selectIndex = 0;
    const QVector<commands::ShortcutPreset> presets = m_controller->presets();
    for (const commands::ShortcutPreset &preset : presets) {
        const QString label =
            preset.builtin ? preset.name : tr("%1（已保存）").arg(preset.name);
        m_schemeCombo->addItem(label, preset.id);
        const int index = m_schemeCombo->count() - 1;
        m_schemeCombo->setItemData(index, preset.description, Qt::ToolTipRole);
        if (preset.id == activeId) {
            selectIndex = index;
        }
    }
    m_schemeCombo->setCurrentIndex(selectIndex);
    const QString selected = currentSchemeId();
    const bool removable =
        !selected.isEmpty() && !commands::findBuiltinShortcutPreset(selected, nullptr);
    m_removeSchemeButton->setEnabled(removable);
    m_removeSchemeButton->setToolTip(removable ? tr("删除当前自定义方案")
                                               : tr("内置方案不可删除"));
}

void ShortcutSettingsDialog::onApplyScheme()
{
    if (!m_controller) {
        return;
    }
    const QString id = currentSchemeId();
    if (id.isEmpty()) {
        QMessageBox::information(this, tr("应用快捷键方案"),
                                 tr("请先在下拉框选择一个方案。"));
        return;
    }
    QString error;
    if (!m_controller->applyPreset(id, &error)) {
        QMessageBox::warning(this, tr("应用快捷键方案失败"), error);
        return;
    }
    reloadTable();
}

void ShortcutSettingsDialog::onSaveScheme()
{
    if (!m_controller) {
        return;
    }
    bool accepted = false;
    const QString name =
        QInputDialog::getText(this, tr("另存快捷键方案"), tr("方案名称："),
                              QLineEdit::Normal, QString(), &accepted)
            .trimmed();
    if (!accepted || name.isEmpty()) {
        return;
    }
    QString presetId;
    QString error;
    if (!m_controller->savePreset(name, &presetId, &error)) {
        QMessageBox::warning(this, tr("保存快捷键方案失败"), error);
        return;
    }
    reloadTable();
    const int index = m_schemeCombo->findData(presetId);
    if (index >= 0) {
        m_schemeCombo->setCurrentIndex(index);
    }
}

void ShortcutSettingsDialog::onRemoveScheme()
{
    if (!m_controller) {
        return;
    }
    const QString id = currentSchemeId();
    if (id.isEmpty() || commands::findBuiltinShortcutPreset(id, nullptr)) {
        QMessageBox::information(this, tr("删除快捷键方案"), tr("内置方案不可删除。"));
        return;
    }
    const QString name = m_schemeCombo->currentText();
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("删除快捷键方案"),
        tr("确定删除方案「%1」吗？当前生效的快捷键不会被改动。").arg(name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->removePreset(id, &error)) {
        QMessageBox::warning(this, tr("删除快捷键方案失败"), error);
        return;
    }
    reloadTable();
}

void ShortcutSettingsDialog::onExport()
{
    if (!m_controller) {
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出快捷键"), QStringLiteral("miaolan-shortcuts.json"),
        tr("JSON 文件 (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!m_controller->exportShortcuts(path, &error)) {
        QMessageBox::warning(this, tr("导出快捷键失败"), error);
        return;
    }
    QMessageBox::information(this, tr("导出快捷键"), tr("已导出到：%1").arg(path));
}

void ShortcutSettingsDialog::onImport()
{
    if (!m_controller) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, tr("导入快捷键"), QString(), tr("JSON 文件 (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!m_controller->importShortcuts(path, &error)) {
        QMessageBox::warning(this, tr("导入快捷键失败"), error);
        return;
    }
    reloadTable();
    QMessageBox::information(this, tr("导入快捷键"), tr("快捷键已导入并生效。"));
}

} // namespace ui
} // namespace miaolan
