#include "ui/dialogs/IndexSettingsDialog.h"

#include "commands/QuickSearchController.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

IndexSettingsDialog::IndexSettingsDialog(commands::QuickSearchController *controller,
                                         QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("索引设置"));
    setMinimumSize(560, 460);

    auto *root = new QVBoxLayout(this);
    auto *intro = new QLabel(
        tr("快速检索索引下列本地目录与远程索引源（不默认全盘）。隐藏项（以 . 开头）始终跳过；"
           "排除规则每行一个名称或通配符，命中任一路径段即跳过，远程目录同样适用。"),
        this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    m_contentCheck = new QCheckBox(
        tr("索引文本文件内容（支持按内容检索；纯文本类文件，单个文件上限 1 MB）"), this);
    if (m_controller) {
        m_contentCheck->setChecked(m_controller->contentSearchEnabled());
    }
    root->addWidget(m_contentCheck);

    auto *rootsGroup = new QGroupBox(tr("索引目录"), this);
    auto *rootsLayout = new QHBoxLayout(rootsGroup);
    m_rootsList = new QListWidget(rootsGroup);
    if (m_controller) {
        m_rootsList->addItems(m_controller->roots());
    }
    rootsLayout->addWidget(m_rootsList, 1);
    auto *rootButtons = new QVBoxLayout();
    auto *addButton = new QPushButton(tr("添加目录…"), rootsGroup);
    auto *removeButton = new QPushButton(tr("移除所选"), rootsGroup);
    rootButtons->addWidget(addButton);
    rootButtons->addWidget(removeButton);
    rootButtons->addStretch(1);
    rootsLayout->addLayout(rootButtons);
    root->addWidget(rootsGroup, 2);

    connect(addButton, &QPushButton::clicked, this, &IndexSettingsDialog::addDirectory);
    connect(removeButton, &QPushButton::clicked, this, &IndexSettingsDialog::removeSelected);

    auto *excludesGroup = new QGroupBox(tr("排除规则"), this);
    auto *excludesLayout = new QVBoxLayout(excludesGroup);
    m_excludesEdit = new QPlainTextEdit(excludesGroup);
    if (m_controller) {
        m_excludesEdit->setPlainText(m_controller->excludes().join(QLatin1Char('\n')));
    }
    excludesLayout->addWidget(m_excludesEdit, 1);
    auto *resetButton = new QPushButton(tr("恢复默认规则"), excludesGroup);
    excludesLayout->addWidget(resetButton, 0, Qt::AlignLeft);
    connect(resetButton, &QPushButton::clicked, this, &IndexSettingsDialog::resetExcludes);
    root->addWidget(excludesGroup, 1);

    buildRemoteSection(root);

    auto *maintenance = new QHBoxLayout();
    auto *validateButton = new QPushButton(tr("校验根目录"), this);
    auto *rescanButton = new QPushButton(tr("重新扫描"), this);
    auto *rebuildButton = new QPushButton(tr("重建索引"), this);
    maintenance->addWidget(validateButton);
    maintenance->addWidget(rescanButton);
    maintenance->addWidget(rebuildButton);
    maintenance->addStretch(1);
    root->addLayout(maintenance);
    connect(validateButton, &QPushButton::clicked, this, &IndexSettingsDialog::validateRoots);
    connect(rescanButton, &QPushButton::clicked, this, &IndexSettingsDialog::rescanIndex);
    connect(rebuildButton, &QPushButton::clicked, this, &IndexSettingsDialog::rebuildIndex);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &IndexSettingsDialog::acceptChanges);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

void IndexSettingsDialog::addDirectory()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("选择要索引的目录"));
    if (dir.isEmpty()) {
        return;
    }
    const QString cleaned = dir.endsWith(QLatin1Char('/')) && dir.size() > 1
                                ? dir.left(dir.size() - 1)
                                : dir;
    for (int i = 0; i < m_rootsList->count(); ++i) {
        if (m_rootsList->item(i)->text() == cleaned) {
            return;
        }
    }
    m_rootsList->addItem(cleaned);
}

void IndexSettingsDialog::removeSelected()
{
    const QList<QListWidgetItem *> selected = m_rootsList->selectedItems();
    if (selected.isEmpty()) {
        return;
    }
    for (QListWidgetItem *item : selected) {
        delete m_rootsList->takeItem(m_rootsList->row(item));
    }
}

void IndexSettingsDialog::resetExcludes()
{
    m_excludesEdit->setPlainText(
        commands::QuickSearchController::defaultExcludes().join(QLatin1Char('\n')));
}

void IndexSettingsDialog::validateRoots()
{
    if (!m_controller) {
        return;
    }
    const QStringList invalid = m_controller->invalidRoots(currentRoots());
    if (invalid.isEmpty()) {
        QMessageBox::information(this, tr("校验根目录"), tr("列出的目录均可访问。"));
        return;
    }
    QMessageBox::warning(this, tr("校验根目录"),
                         tr("以下目录当前不可用（不存在、不是目录或不可读）：\n\n%1")
                             .arg(invalid.join(QLatin1Char('\n'))));
}

void IndexSettingsDialog::rebuildIndex()
{
    if (!m_controller) {
        return;
    }
    applyConfig();
    m_controller->rebuildIndex();
    QMessageBox::information(this, tr("重建索引"),
                             tr("已开始重建索引，进度会显示在检索页底栏。"));
}

void IndexSettingsDialog::rescanIndex()
{
    if (!m_controller) {
        return;
    }
    applyConfig();
    m_controller->rescan();
}

void IndexSettingsDialog::acceptChanges()
{
    const QStringList roots = currentRoots();
    if (roots.isEmpty()) {
        QMessageBox::warning(this, tr("索引设置"), tr("至少保留一个索引目录。"));
        return;
    }
    const QStringList invalid =
        m_controller ? m_controller->invalidRoots(roots) : QStringList();
    if (!invalid.isEmpty()) {
        const auto answer = QMessageBox::question(
            this, tr("索引设置"),
            tr("以下目录当前不可用：\n\n%1\n\n仍要保存这些设置吗？").arg(invalid.join(QLatin1Char('\n'))));
        if (answer != QMessageBox::Yes) {
            return;
        }
    }
    if (!applyConfig()) {
        return;
    }
    accept();
}

bool IndexSettingsDialog::applyConfig()
{
    if (!m_controller) {
        return false;
    }
    if (!m_controller->saveConfig(currentRoots(), currentExcludes())) {
        return false;
    }
    QString error;
    if (!m_controller->saveRemoteSources(currentRemoteSources(), &error)) {
        QMessageBox::warning(this, tr("索引设置"),
                             tr("保存远程索引源失败：%1").arg(error));
        return false;
    }
    if (m_remoteRefreshSpin
        && !m_controller->setRemoteAutoRefreshMinutes(m_remoteRefreshSpin->value(), &error)) {
        QMessageBox::warning(this, tr("索引设置"),
                             tr("保存自动刷新间隔失败：%1").arg(error));
        return false;
    }
    if (m_contentCheck
        && !m_controller->setContentSearchEnabled(m_contentCheck->isChecked(), &error)) {
        QMessageBox::warning(this, tr("索引设置"),
                             tr("保存内容索引设置失败：%1").arg(error));
        return false;
    }
    return true;
}

QStringList IndexSettingsDialog::currentRoots() const
{
    QStringList roots;
    for (int i = 0; i < m_rootsList->count(); ++i) {
        const QString text = m_rootsList->item(i)->text().trimmed();
        if (!text.isEmpty() && !roots.contains(text)) {
            roots.append(text);
        }
    }
    return roots;
}

QStringList IndexSettingsDialog::currentExcludes() const
{
    QStringList excludes;
    const QStringList lines = m_excludesEdit->toPlainText().split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString text = line.trimmed();
        if (!text.isEmpty() && !excludes.contains(text)) {
            excludes.append(text);
        }
    }
    return excludes;
}

} // namespace ui
} // namespace miaolan
