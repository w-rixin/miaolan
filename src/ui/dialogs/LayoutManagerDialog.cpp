#include "ui/dialogs/LayoutManagerDialog.h"

#include "commands/LayoutController.h"
#include "domain/LayoutConfig.h"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

LayoutManagerDialog::LayoutManagerDialog(commands::LayoutController *controller,
                                         QWidget *parent)
    : QDialog(parent),
      m_controller(controller)
{
    setWindowTitle(tr("管理布局"));
    resize(560, 360);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("已保存的命名布局（双击即可切换）："), this));

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels(QStringList{tr("布局名称"), tr("摘要")});
    m_tree->setRootIsDecorated(false);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tree->setColumnWidth(0, 200);
    layout->addWidget(m_tree, 1);

    auto *buttonRow = new QHBoxLayout();
    m_applyButton = new QPushButton(tr("切换到此布局"), this);
    m_applyButton->setDefault(true);
    buttonRow->addWidget(m_applyButton);
    m_overwriteButton = new QPushButton(tr("用当前覆盖"), this);
    buttonRow->addWidget(m_overwriteButton);
    m_renameButton = new QPushButton(tr("重命名…"), this);
    buttonRow->addWidget(m_renameButton);
    m_removeButton = new QPushButton(tr("删除"), this);
    buttonRow->addWidget(m_removeButton);
    buttonRow->addStretch(1);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    buttonRow->addWidget(closeButton);
    layout->addLayout(buttonRow);

    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem *, int) { onApply(); });
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *,
                                                                   QTreeWidgetItem *) {
        updateButtons();
    });
    connect(m_applyButton, &QPushButton::clicked, this, &LayoutManagerDialog::onApply);
    connect(m_overwriteButton, &QPushButton::clicked, this, &LayoutManagerDialog::onOverwrite);
    connect(m_renameButton, &QPushButton::clicked, this, &LayoutManagerDialog::onRename);
    connect(m_removeButton, &QPushButton::clicked, this, &LayoutManagerDialog::onRemove);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    if (m_controller) {
        connect(m_controller, &commands::LayoutController::layoutsChanged, this,
                &LayoutManagerDialog::reload);
    }
    reload();
}

QString LayoutManagerDialog::selectedName() const
{
    const QTreeWidgetItem *item = m_tree->currentItem();
    if (!item) {
        return QString();
    }
    return item->data(0, Qt::UserRole).toString();
}

void LayoutManagerDialog::selectName(const QString &name)
{
    for (int row = 0; row < m_tree->topLevelItemCount(); ++row) {
        QTreeWidgetItem *item = m_tree->topLevelItem(row);
        if (item && item->data(0, Qt::UserRole).toString() == name) {
            m_tree->setCurrentItem(item);
            break;
        }
    }
    updateButtons();
}

void LayoutManagerDialog::updateButtons()
{
    const bool hasSelection = !selectedName().isEmpty();
    m_applyButton->setEnabled(hasSelection);
    m_overwriteButton->setEnabled(hasSelection);
    m_renameButton->setEnabled(hasSelection);
    m_removeButton->setEnabled(hasSelection);
}

void LayoutManagerDialog::reload()
{
    const QString keep = selectedName();
    m_tree->clear();
    int selectRow = -1;
    if (m_controller) {
        const QStringList names = m_controller->names();
        for (const QString &name : names) {
            const domain::LayoutConfig config = m_controller->layoutFor(name);
            QStringList parts;
            parts.append(config.dualPane ? tr("双栏") : tr("单栏"));
            parts.append(tr("左 %1 个标签").arg(config.panes[0].tabs.size()));
            if (config.dualPane) {
                parts.append(tr("右 %1 个标签").arg(config.panes[1].tabs.size()));
            }
            if (config.previewVisible) {
                parts.append(tr("预览面板"));
            }
            auto *item = new QTreeWidgetItem(m_tree);
            item->setText(0, name);
            item->setText(1, parts.join(QStringLiteral(" · ")));
            item->setData(0, Qt::UserRole, name);
            if (name == keep && selectRow < 0) {
                selectRow = m_tree->indexOfTopLevelItem(item);
            }
        }
    }
    if (m_tree->topLevelItemCount() == 0) {
        auto *empty = new QTreeWidgetItem(m_tree);
        empty->setText(0, tr("（暂无保存的布局）"));
        empty->setFlags(Qt::NoItemFlags);
    } else if (selectRow < 0) {
        selectRow = 0;
    }
    if (selectRow >= 0) {
        m_tree->setCurrentItem(m_tree->topLevelItem(selectRow));
    }
    updateButtons();
}

void LayoutManagerDialog::showError(const QString &title, const QString &error)
{
    QMessageBox::warning(this, title, error.isEmpty() ? tr("操作失败") : error);
}

void LayoutManagerDialog::onApply()
{
    const QString name = selectedName();
    if (!m_controller || name.isEmpty()) {
        return;
    }
    QString error;
    if (!m_controller->apply(name, &error)) {
        showError(tr("切换布局失败"), error);
        return;
    }
    accept();
}

void LayoutManagerDialog::onOverwrite()
{
    const QString name = selectedName();
    if (!m_controller || name.isEmpty()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("用当前覆盖"), tr("用当前工作区覆盖布局「%1」吗？").arg(name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->saveCurrent(name, true, &error)) {
        showError(tr("覆盖布局失败"), error);
        return;
    }
    selectName(name);
}

void LayoutManagerDialog::onRename()
{
    const QString name = selectedName();
    if (!m_controller || name.isEmpty()) {
        return;
    }
    bool ok = false;
    const QString input = QInputDialog::getText(this, tr("重命名布局"), tr("新名称："),
                                                QLineEdit::Normal, name, &ok);
    if (!ok) {
        return;
    }
    const QString newName = commands::LayoutController::normalizeName(input);
    if (newName.isEmpty()) {
        showError(tr("重命名布局失败"),
                  tr("布局名称不能为空，且不超过 %1 个字符")
                      .arg(commands::LayoutController::kMaxNameLength));
        return;
    }
    QString error;
    if (!m_controller->rename(name, newName, &error)) {
        showError(tr("重命名布局失败"), error);
        return;
    }
    selectName(newName);
}

void LayoutManagerDialog::onRemove()
{
    const QString name = selectedName();
    if (!m_controller || name.isEmpty()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("删除布局"), tr("确定删除布局「%1」吗？").arg(name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->remove(name, &error)) {
        showError(tr("删除布局失败"), error);
    }
}

} // namespace ui
} // namespace miaolan
