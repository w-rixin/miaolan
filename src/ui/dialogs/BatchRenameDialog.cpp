#include "ui/dialogs/BatchRenameDialog.h"

#include "commands/FileActions.h"
#include "infra/PathUtils.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

BatchRenameDialog::BatchRenameDialog(commands::FileActions *actions,
                                     const QStringList &sourcePaths,
                                     const QStringList &existingNames, QWidget *parent)
    : QDialog(parent),
      m_actions(actions),
      m_sourcePaths(sourcePaths),
      m_existingNames(existingNames)
{
    setWindowTitle(tr("批量重命名"));
    setModal(true);
    resize(680, 460);

    auto *root = new QVBoxLayout(this);
    root->addWidget(new QLabel(tr("将对选中的 %1 个项目进行批量重命名").arg(sourcePaths.size()),
                               this));

    auto *templateRow = new QHBoxLayout();
    templateRow->addWidget(new QLabel(tr("模板："), this));
    m_templateEdit = new QLineEdit(QStringLiteral("{name}{ext}"), this);
    m_templateEdit->setToolTip(
        tr("可用变量：{name} 基名、{ext} 扩展名、{n} 序号、{n:3} 补零、{date} 日期；{{ }} 为字面花括号"));
    templateRow->addWidget(m_templateEdit, 1);
    root->addLayout(templateRow);

    auto *regexRow = new QHBoxLayout();
    m_regexCheck = new QCheckBox(tr("正则替换基名："), this);
    regexRow->addWidget(m_regexCheck);
    m_patternEdit = new QLineEdit(this);
    m_patternEdit->setPlaceholderText(tr("查找正则，例如 (\\d+)"));
    regexRow->addWidget(m_patternEdit, 1);
    regexRow->addWidget(new QLabel(tr("→"), this));
    m_replaceEdit = new QLineEdit(this);
    m_replaceEdit->setPlaceholderText(tr("替换为，例如 [\\1]"));
    regexRow->addWidget(m_replaceEdit, 1);
    root->addLayout(regexRow);

    auto *optionRow = new QHBoxLayout();
    m_caseCheck = new QCheckBox(tr("忽略大小写"), this);
    optionRow->addWidget(m_caseCheck);
    optionRow->addSpacing(12);
    optionRow->addWidget(new QLabel(tr("起始序号："), this));
    m_startSpin = new QSpinBox(this);
    m_startSpin->setRange(0, 999999);
    m_startSpin->setValue(1);
    optionRow->addWidget(m_startSpin);
    optionRow->addWidget(new QLabel(tr("步长："), this));
    m_stepSpin = new QSpinBox(this);
    m_stepSpin->setRange(1, 9999);
    m_stepSpin->setValue(1);
    optionRow->addWidget(m_stepSpin);
    optionRow->addStretch(1);
    root->addLayout(optionRow);

    m_table = new QTableWidget(sourcePaths.size(), 3, this);
    m_table->setHorizontalHeaderLabels(
        QStringList{tr("原名称"), tr("新名称"), tr("状态")});
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    root->addWidget(m_table, 1);

    m_summary = new QLabel(this);
    root->addWidget(m_summary);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch(1);
    auto *cancelButton = new QPushButton(tr("取消"), this);
    m_okButton = new QPushButton(tr("重命名"), this);
    m_okButton->setDefault(true);
    buttonRow->addWidget(cancelButton);
    buttonRow->addWidget(m_okButton);
    root->addLayout(buttonRow);

    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_okButton, &QPushButton::clicked, this, &BatchRenameDialog::applyAndAccept);
    connect(m_templateEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::refreshPreview);
    connect(m_patternEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::refreshPreview);
    connect(m_replaceEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::refreshPreview);
    connect(m_regexCheck, &QCheckBox::toggled, this, &BatchRenameDialog::refreshPreview);
    connect(m_caseCheck, &QCheckBox::toggled, this, &BatchRenameDialog::refreshPreview);
    connect(m_startSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &BatchRenameDialog::refreshPreview);
    connect(m_stepSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &BatchRenameDialog::refreshPreview);

    refreshPreview();
}

domain::RenameRule BatchRenameDialog::currentRule() const
{
    domain::RenameRule rule;
    rule.nameTemplate = m_templateEdit->text();
    rule.useRegex = m_regexCheck->isChecked();
    rule.regexPattern = m_patternEdit->text();
    rule.regexReplacement = m_replaceEdit->text();
    rule.regexCaseInsensitive = m_caseCheck->isChecked();
    rule.startNumber = m_startSpin->value();
    rule.step = m_stepSpin->value();
    return rule;
}

void BatchRenameDialog::refreshPreview()
{
    const bool regexEnabled = m_regexCheck->isChecked();
    m_patternEdit->setEnabled(regexEnabled);
    m_replaceEdit->setEnabled(regexEnabled);
    m_caseCheck->setEnabled(regexEnabled);

    QStringList names;
    names.reserve(m_sourcePaths.size());
    for (const QString &source : m_sourcePaths) {
        names.append(path::displayName(source));
    }
    const domain::RenamePlan plan =
        m_actions ? m_actions->previewBatchRename(names, m_existingNames, currentRule())
                  : domain::RenamePlan();
    m_newNames.clear();
    m_table->setRowCount(plan.items.size());
    int errorCount = 0;
    for (int row = 0; row < plan.items.size(); ++row) {
        const domain::RenameItem &item = plan.items.at(row);
        m_newNames.append(item.newName);
        QString status = tr("不变");
        if (!item.error.isEmpty()) {
            status = item.error;
            ++errorCount;
        } else if (item.changed) {
            status = tr("将重命名");
        }
        auto *oldCell = new QTableWidgetItem(item.oldName);
        auto *newCell = new QTableWidgetItem(item.newName);
        auto *statusCell = new QTableWidgetItem(status);
        m_table->setItem(row, 0, oldCell);
        m_table->setItem(row, 1, newCell);
        m_table->setItem(row, 2, statusCell);
    }

    m_okButton->setEnabled(plan.executable());
    if (!plan.ruleError.isEmpty()) {
        m_summary->setText(plan.ruleError);
    } else if (errorCount > 0) {
        m_summary->setText(tr("存在 %1 个问题，请调整规则后再试").arg(errorCount));
    } else if (plan.changedCount() == 0) {
        m_summary->setText(tr("没有项目会被重命名"));
    } else {
        m_summary->setText(tr("将重命名 %1 个项目").arg(plan.changedCount()));
    }
}

void BatchRenameDialog::applyAndAccept()
{
    if (!m_actions || !m_okButton->isEnabled()) {
        return;
    }
    m_actions->batchRename(m_sourcePaths, m_newNames);
    accept();
}

} // namespace ui
} // namespace miaolan
