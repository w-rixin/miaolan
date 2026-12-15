#include "ui/pane/PaneWidget.h"

#include <QLabel>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

PaneWidget::PaneWidget(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_locationLabel = new QLabel(this);
    m_locationLabel->setContentsMargins(8, 5, 8, 5);
    m_locationLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_locationLabel);

    m_placeholder = new QLabel(QStringLiteral("文件列表在 M1 接入"), this);
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setEnabled(false);
    layout->addWidget(m_placeholder, 1);

    setLocationText(QStringLiteral("未打开目录"));
}

void PaneWidget::setLocationText(const QString &text)
{
    m_locationLabel->setText(text);
}

} // namespace ui
} // namespace miaolan
