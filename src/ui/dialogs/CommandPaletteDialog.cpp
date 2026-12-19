#include "ui/dialogs/CommandPaletteDialog.h"

#include "commands/CommandRegistry.h"

#include <QAbstractItemView>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

namespace {

// 简单的子序列模糊匹配：needle 的字符按顺序出现在 text 中即命中（大小写不敏感）。
bool fuzzyMatch(const QString &text, const QString &needle)
{
    if (needle.isEmpty()) {
        return true;
    }
    int cursor = 0;
    const QString lowered = text.toLower();
    const QString query = needle.toLower().trimmed();
    for (int i = 0; i < lowered.size() && cursor < query.size(); ++i) {
        if (lowered.at(i) == query.at(cursor)) {
            ++cursor;
        }
    }
    return cursor == query.size();
}

} // namespace

CommandPaletteDialog::CommandPaletteDialog(commands::CommandRegistry *registry, QWidget *parent)
    : QDialog(parent), m_registry(registry)
{
    setWindowTitle(tr("命令面板"));
    setModal(true);
    resize(560, 420);

    auto *root = new QVBoxLayout(this);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("输入命令名称或关键词以搜索…"));
    m_search->setClearButtonEnabled(true);
    root->addWidget(m_search);

    m_list = new QListWidget(this);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setAlternatingRowColors(true);
    root->addWidget(m_list, 1);

    m_hint = new QLabel(tr("↑ ↓ 选择　Enter 执行　Esc 关闭"), this);
    root->addWidget(m_hint);

    if (m_registry) {
        const QStringList ids = m_registry->commandIds();
        for (const QString &id : ids) {
            m_ids.append(id);
            m_titles.append(m_registry->title(id));
        }
    }

    connect(m_search, &QLineEdit::textChanged, this, &CommandPaletteDialog::onTextChanged);
    connect(m_list, &QListWidget::itemActivated, this, &CommandPaletteDialog::executeAndClose);

    rebuildList(QString());
    m_search->setFocus();
}

void CommandPaletteDialog::rebuildList(const QString &needle)
{
    m_list->clear();
    m_visibleIds.clear();
    for (int i = 0; i < m_ids.size(); ++i) {
        const QString &id = m_ids.at(i);
        const QString &title = m_titles.at(i);
        if (!fuzzyMatch(title, needle) && !fuzzyMatch(id, needle)) {
            continue;
        }
        QString label = title;
        const QKeySequence shortcut = m_registry ? m_registry->shortcut(id) : QKeySequence();
        if (!shortcut.isEmpty()) {
            label += QStringLiteral("    ") + shortcut.toString(QKeySequence::NativeText);
        }
        auto *item = new QListWidgetItem(label, m_list);
        item->setData(Qt::UserRole, id);
        m_visibleIds.append(id);
    }
    if (m_list->count() > 0) {
        m_list->setCurrentRow(0);
    }
    m_hint->setText(tr("共 %1 项命令　↑ ↓ 选择　Enter 执行　Esc 关闭").arg(m_list->count()));
}

void CommandPaletteDialog::onTextChanged(const QString &text)
{
    rebuildList(text);
}

void CommandPaletteDialog::keyPressEvent(QKeyEvent *event)
{
    if (!event) {
        QDialog::keyPressEvent(event);
        return;
    }
    const int key = event->key();
    if (key == Qt::Key_Up || key == Qt::Key_Down) {
        const int count = m_list->count();
        if (count > 0) {
            const int row = m_list->currentRow();
            const int delta = key == Qt::Key_Up ? -1 : 1;
            m_list->setCurrentRow((row + delta + count) % count);
            event->accept();
            return;
        }
    } else if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        executeAndClose();
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
}

QString CommandPaletteDialog::currentCommandId() const
{
    const int row = m_list->currentRow();
    if (row < 0 || row >= m_visibleIds.size()) {
        return QString();
    }
    return m_visibleIds.at(row);
}

void CommandPaletteDialog::executeAndClose()
{
    const QString id = currentCommandId();
    if (id.isEmpty()) {
        return;
    }
    accept();
    if (m_registry) {
        m_registry->execute(id);
    }
}

} // namespace ui
} // namespace miaolan
