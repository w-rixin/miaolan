#include "ui/dialogs/ShortcutSettingsDialog.h"

#include "commands/CommandRegistry.h"
#include "commands/ShortcutController.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {
namespace {

QString sequenceText(const QKeySequence &sequence)
{
    return sequence.isEmpty() ? QStringLiteral("—") : sequence.toString(QKeySequence::NativeText);
}

} // namespace

ShortcutSettingsDialog::ShortcutSettingsDialog(commands::ShortcutController *controller,
                                               QWidget *parent)
    : QDialog(parent),
      m_controller(controller)
{
    setWindowTitle(tr("快捷键设置"));
    resize(640, 520);
    auto *layout = new QVBoxLayout(this);

    m_filterEdit = new QLineEdit(this);
    m_filterEdit->setPlaceholderText(tr("按名称或命令 ID 筛选…"));
    m_filterEdit->setClearButtonEnabled(true);
    layout->addWidget(m_filterEdit);
    buildSchemeRow(layout);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels({tr("命令"), tr("当前快捷键"), tr("默认快捷键")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    layout->addWidget(m_table, 1);

    auto *editRow = new QHBoxLayout();
    m_editLabel = new QLabel(tr("请选择要修改的命令"), this);
    editRow->addWidget(m_editLabel, 1);
    m_editor = new QKeySequenceEdit(this);
    m_editor->setMaximumWidth(200);
    editRow->addWidget(m_editor);
    m_applyButton = new QPushButton(tr("应用"), this);
    editRow->addWidget(m_applyButton);
    m_resetButton = new QPushButton(tr("恢复默认"), this);
    editRow->addWidget(m_resetButton);
    layout->addLayout(editRow);

    auto *bottomRow = new QHBoxLayout();
    m_resetAllButton = new QPushButton(tr("全部恢复默认"), this);
    bottomRow->addWidget(m_resetAllButton);
    m_exportButton = new QPushButton(tr("导出…"), this);
    m_exportButton->setToolTip(tr("将当前快捷键覆盖导出为 JSON 文件"));
    bottomRow->addWidget(m_exportButton);
    m_importButton = new QPushButton(tr("导入…"), this);
    m_importButton->setToolTip(tr("从 JSON 文件导入快捷键覆盖"));
    bottomRow->addWidget(m_importButton);
    bottomRow->addStretch(1);
    m_closeButton = new QPushButton(tr("关闭"), this);
    m_closeButton->setDefault(true);
    bottomRow->addWidget(m_closeButton);
    layout->addLayout(bottomRow);

    connect(m_filterEdit, &QLineEdit::textChanged, this,
            [this](const QString &) { reloadTable(); });
    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &ShortcutSettingsDialog::onSelectionChanged);
    connect(m_applyButton, &QPushButton::clicked, this, &ShortcutSettingsDialog::onApply);
    connect(m_resetButton, &QPushButton::clicked, this, &ShortcutSettingsDialog::onReset);
    connect(m_resetAllButton, &QPushButton::clicked, this, &ShortcutSettingsDialog::onResetAll);
    connect(m_exportButton, &QPushButton::clicked, this, &ShortcutSettingsDialog::onExport);
    connect(m_importButton, &QPushButton::clicked, this, &ShortcutSettingsDialog::onImport);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::accept);

    reloadTable();
}

QString ShortcutSettingsDialog::commandIdAt(int row) const
{
    const QTableWidgetItem *item = m_table->item(row, 0);
    return item ? item->data(Qt::UserRole).toString() : QString();
}

void ShortcutSettingsDialog::reloadTable()
{
    reloadSchemeCombo();
    const QString filter = m_filterEdit->text().trimmed();
    const QString keepId = m_currentId;
    commands::CommandRegistry *registry = m_controller ? m_controller->registry() : nullptr;
    const QStringList ids = registry ? registry->commandIds() : QStringList();

    const QSignalBlocker blocker(m_table);
    m_table->setRowCount(0);
    int selectRow = -1;
    for (const QString &id : ids) {
        const QString title = registry->title(id);
        if (!filter.isEmpty() && !title.contains(filter, Qt::CaseInsensitive)
            && !id.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        auto *titleItem = new QTableWidgetItem(title);
        titleItem->setData(Qt::UserRole, id);
        titleItem->setToolTip(id);
        QString currentText = sequenceText(registry->shortcut(id));
        if (registry->hasShortcutOverride(id)) {
            currentText += tr("（自定义）");
        }
        m_table->setItem(row, 0, titleItem);
        m_table->setItem(row, 1, new QTableWidgetItem(currentText));
        m_table->setItem(row, 2,
                         new QTableWidgetItem(sequenceText(registry->defaultShortcut(id))));
        if (id == keepId) {
            selectRow = row;
        }
    }
    if (selectRow >= 0) {
        m_table->setCurrentCell(selectRow, 0);
        m_table->selectRow(selectRow);
    } else {
        m_currentId.clear();
    }
    onSelectionChanged();
}

void ShortcutSettingsDialog::onSelectionChanged()
{
    const int row = m_table->currentRow();
    const QString id = row >= 0 ? commandIdAt(row) : QString();
    if (id.isEmpty() || !m_controller) {
        m_currentId.clear();
        m_editLabel->setText(tr("请选择要修改的命令"));
        m_editor->setEnabled(false);
        m_applyButton->setEnabled(false);
        m_resetButton->setEnabled(false);
        return;
    }
    m_currentId = id;
    commands::CommandRegistry *registry = m_controller->registry();
    m_editLabel->setText(tr("为「%1」设置快捷键").arg(registry->title(id)));
    {
        const QSignalBlocker blocker(m_editor);
        m_editor->setKeySequence(registry->shortcut(id));
    }
    m_editor->setEnabled(true);
    m_applyButton->setEnabled(true);
    m_resetButton->setEnabled(registry->hasShortcutOverride(id));
}

void ShortcutSettingsDialog::onApply()
{
    if (m_currentId.isEmpty() || !m_controller) {
        return;
    }
    QString error;
    if (!m_controller->setShortcut(m_currentId, m_editor->keySequence(), &error)) {
        QMessageBox::warning(this, tr("设置快捷键失败"), error);
        return;
    }
    reloadTable();
}

void ShortcutSettingsDialog::onReset()
{
    if (m_currentId.isEmpty() || !m_controller) {
        return;
    }
    QString error;
    if (!m_controller->resetShortcut(m_currentId, &error)) {
        QMessageBox::warning(this, tr("恢复默认快捷键失败"), error);
        return;
    }
    reloadTable();
}

void ShortcutSettingsDialog::onResetAll()
{
    if (!m_controller) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("全部恢复默认"), tr("确定清除所有自定义快捷键并恢复默认吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->resetAll(&error)) {
        QMessageBox::warning(this, tr("恢复默认快捷键失败"), error);
        return;
    }
    reloadTable();
}

} // namespace ui
} // namespace miaolan
