#include "ui/dialogs/FileTypeSettingsDialog.h"

#include "commands/FileTypeController.h"
#include "domain/FileTypeRule.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>

namespace miaolan {
namespace ui {

void FileTypeSettingsDialog::onSelectionChanged()
{
    if (!m_list) {
        return;
    }
    QListWidgetItem *item = m_list->currentItem();
    if (!item || !(item->flags() & Qt::ItemIsEnabled)) {
        return;
    }
    const QString suffix = item->data(Qt::UserRole).toString();
    if (!suffix.isEmpty()) {
        fillForm(suffix);
    }
}

void FileTypeSettingsDialog::onNew()
{
    const QSignalBlocker blocker(m_list);
    m_list->setCurrentItem(nullptr);
    m_list->clearSelection();
    clearForm();
}

void FileTypeSettingsDialog::onBrowseCommand()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("选择程序"), QStringLiteral("/usr/bin"));
    if (!path.isEmpty()) {
        m_commandEdit->setText(path);
    }
}

void FileTypeSettingsDialog::onPickColor()
{
    QColor initial(m_colorEdit->text().trimmed());
    if (!initial.isValid()) {
        initial = QColor(Qt::black);
    }
    const QColor chosen = QColorDialog::getColor(initial, this, tr("选择行颜色"));
    if (chosen.isValid()) {
        m_colorEdit->setText(chosen.name().toUpper());
    }
}

void FileTypeSettingsDialog::onSave()
{
    if (!m_controller) {
        return;
    }
    domain::FileTypeRule rule;
    rule.suffix = m_suffixEdit->text();
    rule.kind = static_cast<domain::FileKind>(m_kindCombo->currentData().toInt());
    rule.iconName = m_iconEdit->text();
    rule.color = m_colorEdit->text();
    rule.command = m_commandEdit->text();
    rule.arguments = formArguments();
    const QString original = m_editingSuffix;
    QString error;
    bool ok = false;
    if (original.isEmpty()) {
        ok = m_controller->addRule(rule, &error);
    } else {
        ok = m_controller->updateRule(original, rule, &error);
    }
    if (!ok) {
        showError(tr("保存文件类型失败"), error);
        return;
    }
    m_editingSuffix = domain::normalizeFileTypeSuffix(rule.suffix);
    reload();
    selectSuffix(m_editingSuffix);
    fillForm(m_editingSuffix);
}

void FileTypeSettingsDialog::onDelete()
{
    if (!m_controller || m_editingSuffix.isEmpty()) {
        return;
    }
    if (QMessageBox::question(this, tr("删除文件类型"),
                              tr("确定删除扩展名 %1 的自定义规则？").arg(m_editingSuffix))
        != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->removeRule(m_editingSuffix, &error)) {
        showError(tr("删除文件类型失败"), error);
        return;
    }
    clearForm();
}

void FileTypeSettingsDialog::onClearAll()
{
    if (!m_controller || m_controller->rules().isEmpty()) {
        return;
    }
    if (QMessageBox::question(this, tr("清空自定义规则"),
                              tr("确定清空全部自定义文件类型规则？内置分类不受影响。"))
        != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->clearRules(&error)) {
        showError(tr("清空规则失败"), error);
        return;
    }
    clearForm();
}

} // namespace ui
} // namespace miaolan
