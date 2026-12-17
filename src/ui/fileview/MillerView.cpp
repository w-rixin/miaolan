#include "ui/fileview/MillerView.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLayoutItem>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>

namespace miaolan {
namespace ui {

MillerView::MillerView(QWidget *parent)
    : QWidget(parent)
{
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scroll->setFrameShape(QFrame::NoFrame);

    m_columnsHost = new QWidget(m_scroll);
    m_columnsLayout = new QHBoxLayout(m_columnsHost);
    m_columnsLayout->setContentsMargins(0, 0, 0, 0);
    m_columnsLayout->setSpacing(0);
    m_columnsLayout->addStretch(1);
    m_scroll->setWidget(m_columnsHost);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(m_scroll);
}

void MillerView::setEntryProvider(EntryProvider provider)
{
    m_provider = std::move(provider);
}

void MillerView::setRootPath(const QString &root)
{
    // 同一路径的常规刷新（如 inotify 触发）不重建列，避免打断用户已展开的层级。
    if (m_root == root && !m_pendingEnsure) {
        return;
    }
    m_root = root;
    clear();
    m_pendingEnsure = true;
    if (isVisible()) {
        ensureColumns();
    }
}

void MillerView::clear()
{
    while (m_columnsLayout->count() > 1) {
        QLayoutItem *item = m_columnsLayout->takeAt(m_columnsLayout->count() - 2);
        if (item) {
            if (QWidget *widget = item->widget()) {
                widget->deleteLater();
            }
            delete item;
        }
    }
}

void MillerView::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_pendingEnsure) {
        m_pendingEnsure = false;
        ensureColumns();
    }
}

void MillerView::ensureColumns()
{
    if (!m_root.isEmpty() && m_columnsLayout->count() == 1) {
        appendColumn(m_root);
    }
}

void MillerView::scrollToEnd()
{
    m_scroll->horizontalScrollBar()->setValue(m_scroll->horizontalScrollBar()->maximum());
}

} // namespace ui
} // namespace miaolan
