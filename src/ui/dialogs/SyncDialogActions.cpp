#include "ui/dialogs/SyncDialog.h"

#include "commands/SyncController.h"
#include "domain/SyncModels.h"
#include "infra/FormatUtils.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>

namespace miaolan {
namespace ui {
namespace {

constexpr int kPathColumn = 0;
constexpr int kDiffColumn = 1;
constexpr int kLeftColumn = 2;
constexpr int kRightColumn = 3;
constexpr int kActionColumn = 4;

} // namespace

void SyncDialog::onBrowseLeft()
{
    const QString path =
        QFileDialog::getExistingDirectory(this, tr("选择左目录"), m_leftEdit->text());
    if (!path.isEmpty()) {
        m_leftEdit->setText(path);
    }
}

void SyncDialog::onBrowseRight()
{
    const QString path =
        QFileDialog::getExistingDirectory(this, tr("选择右目录"), m_rightEdit->text());
    if (!path.isEmpty()) {
        m_rightEdit->setText(path);
    }
}

void SyncDialog::onCompare()
{
    if (!m_controller) {
        return;
    }
    domain::SyncOptions options;
    options.recursive = m_recursiveCheck->isChecked();
    options.includeHidden = m_hiddenCheck->isChecked();
    QString error;
    if (!m_controller->compare(m_leftEdit->text().trimmed(), m_rightEdit->text().trimmed(),
                               options, &error)) {
        QMessageBox::warning(this, tr("比较失败"),
                             error.isEmpty() ? tr("无法比较左右目录") : error);
        updateSummary();
        return;
    }
    fillTable();
}

void SyncDialog::onRefresh()
{
    fillTable();
}

void SyncDialog::fillTable()
{
    if (!m_controller) {
        return;
    }
    const QStringList selected = selectedPaths();
    m_tree->clear();
    for (const domain::SyncEntry &entry : m_controller->entries()) {
        if (m_onlyDiffCheck->isChecked() && entry.diff == domain::SyncDiff::Same) {
            continue;
        }
        auto *item = new QTreeWidgetItem(m_tree);
        item->setText(kPathColumn, entry.relativePath);
        item->setText(kDiffColumn, domain::syncDiffTitle(entry.diff));
        item->setText(kLeftColumn, sideText(entry.leftExists, entry.leftIsDir, entry.leftSize,
                                            entry.leftModifiedSecs));
        item->setText(kRightColumn, sideText(entry.rightExists, entry.rightIsDir, entry.rightSize,
                                             entry.rightModifiedSecs));
        item->setText(kActionColumn, domain::syncActionTitle(entry.action));
        item->setData(kPathColumn, Qt::UserRole, entry.relativePath);
        if (selected.contains(entry.relativePath)) {
            item->setSelected(true);
        }
    }
    updateSummary();
}

void SyncDialog::updateSummary()
{
    if (!m_controller || !m_controller->hasResult()) {
        m_summaryLabel->setText(tr("尚未比较"));
        m_executeButton->setEnabled(false);
        m_savePlanButton->setEnabled(false);
        return;
    }
    int differences = 0;
    for (const domain::SyncEntry &entry : m_controller->entries()) {
        if (entry.diff != domain::SyncDiff::Same) {
            ++differences;
        }
    }
    m_summaryLabel->setText(tr("共 %1 项，差异 %2 项，已勾选动作 %3 项")
                                .arg(m_controller->entries().size())
                                .arg(differences)
                                .arg(m_controller->actionableCount()));
    const int actionable = m_controller->actionableCount();
    m_executeButton->setEnabled(actionable > 0);
    m_savePlanButton->setEnabled(actionable > 0);
}

QStringList SyncDialog::selectedPaths() const
{
    QStringList paths;
    if (!m_tree) {
        return paths;
    }
    const QList<QTreeWidgetItem *> items = m_tree->selectedItems();
    for (QTreeWidgetItem *item : items) {
        const QString relative = item->data(kPathColumn, Qt::UserRole).toString();
        if (!relative.isEmpty()) {
            paths.append(relative);
        }
    }
    return paths;
}

QString SyncDialog::sideText(bool exists, bool isDir, qint64 size, qint64 modifiedSecs) const
{
    if (!exists) {
        return QStringLiteral("—");
    }
    if (isDir) {
        return tr("文件夹");
    }
    return QStringLiteral("%1 · %2").arg(infra::formatByteSize(size),
                                         infra::formatModifiedTime(modifiedSecs));
}

void SyncDialog::applyActionToSelection(domain::SyncAction action)
{
    if (!m_controller) {
        return;
    }
    const QStringList paths = selectedPaths();
    if (paths.isEmpty()) {
        return;
    }
    int failed = 0;
    for (const QString &relative : paths) {
        QString error;
        if (!m_controller->setAction(relative, action, &error)) {
            ++failed;
        }
    }
    if (failed > 0) {
        QMessageBox::information(this, tr("同步动作"),
                                 tr("有 %1 个项目不支持「%2」，已跳过。")
                                     .arg(failed)
                                     .arg(domain::syncActionTitle(action)));
    }
}

void SyncDialog::onSetCopyRight()
{
    applyActionToSelection(domain::SyncAction::CopyToRight);
}

void SyncDialog::onSetCopyLeft()
{
    applyActionToSelection(domain::SyncAction::CopyToLeft);
}

void SyncDialog::onSetNone()
{
    applyActionToSelection(domain::SyncAction::None);
}

void SyncDialog::onSavePlan()
{
    if (!m_controller) {
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, tr("保存同步计划"),
                                                      QStringLiteral("miaolan-sync-plan.json"),
                                                      tr("JSON 文件 (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!m_controller->exportPlan(path, &error)) {
        QMessageBox::warning(this, tr("保存同步计划失败"), error);
        return;
    }
    QMessageBox::information(this, tr("保存同步计划"), tr("已保存到：%1").arg(path));
}

void SyncDialog::onLoadPlan()
{
    if (!m_controller) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this, tr("导入同步计划"), QString(),
                                                      tr("JSON 文件 (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!m_controller->importPlan(path, &error)) {
        QMessageBox::warning(this, tr("导入同步计划失败"), error);
        return;
    }
    QMessageBox::information(this, tr("导入同步计划"), tr("已按计划重新比较并套用可用动作。"));
}

void SyncDialog::onExecute()
{
    if (!m_controller) {
        return;
    }
    const int count = m_controller->actionableCount();
    if (count <= 0) {
        return;
    }
    const QString question =
        tr("将执行 %1 项同步操作：\n\n左：%2\n右：%3\n\n目标中同名文件会被覆盖，是否继续？")
            .arg(count)
            .arg(m_controller->leftRoot(), m_controller->rightRoot());
    if (QMessageBox::question(this, tr("开始同步"), question) != QMessageBox::Yes) {
        return;
    }
    QString error;
    const int queued = m_controller->execute(&error);
    if (queued < 0) {
        QMessageBox::warning(this, tr("同步失败"), error);
        return;
    }
    QMessageBox::information(this, tr("开始同步"),
                             tr("已加入 %1 个同步任务，可在主窗口查看进度。").arg(queued));
    accept();
}

} // namespace ui
} // namespace miaolan
