#include "ui/mainwindow/TitleBar.h"

#include "ui/UiMetrics.h"
#include "ui/mainwindow/FlatMenuBar.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPalette>
#include <QToolButton>

namespace miaolan {
namespace ui {

TitleBar::TitleBar(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("titleBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(kBarHeight);
    const QString border = separatorColorName(palette());
    const QString bg = palette().color(QPalette::Window).name();
    const QString hover = palette().color(QPalette::Window).darker(106).name();
    setStyleSheet(QStringLiteral("QWidget#titleBar { background-color: %1; border-bottom: 1px solid %2; }"
                                 "QToolButton#titleBarButton, QToolButton#titleBarClose { background: transparent;"
                                 " border: none; border-radius: 0px; padding: 0px; }"
                                 "QToolButton#titleBarButton:hover { background-color: %3; }"
                                 "QToolButton#titleBarClose:hover { background-color: #d64545; }")
                      .arg(bg, border, hover));

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 0, 0, 0);
    layout->setSpacing(2);

    m_iconLabel = new QLabel(this);
    m_iconLabel->setPixmap(QIcon(QStringLiteral(":/icons/miaolan.svg")).pixmap(18, 18));
    m_iconLabel->setFixedSize(20, kBarHeight);
    m_iconLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_iconLabel);

    m_menuBar = new FlatMenuBar(this);
    m_menuBar->setFixedHeight(kBarHeight);
    layout->addWidget(m_menuBar, 0);
    layout->addStretch(1);

    m_rightLayout = new QHBoxLayout();
    m_rightLayout->setContentsMargins(0, 0, 0, 0);
    m_rightLayout->setSpacing(2);
    layout->addLayout(m_rightLayout);

    m_minButton = createWindowButton(QStringLiteral(":/icons/win-min.svg"), tr("最小化"),
                                     QStringLiteral("titleBarButton"));
    m_maxButton = createWindowButton(QStringLiteral(":/icons/win-max.svg"), tr("最大化"),
                                     QStringLiteral("titleBarButton"));
    m_closeButton = createWindowButton(QStringLiteral(":/icons/win-close.svg"), tr("关闭"),
                                       QStringLiteral("titleBarClose"));
    layout->addWidget(m_minButton);
    layout->addWidget(m_maxButton);
    layout->addWidget(m_closeButton);

    connect(m_minButton, &QToolButton::clicked, this, [this]() { window()->showMinimized(); });
    connect(m_maxButton, &QToolButton::clicked, this, &TitleBar::toggleMaximize);
    connect(m_closeButton, &QToolButton::clicked, this, [this]() { window()->close(); });
    if (window()) {
        window()->installEventFilter(this);
    }
    updateWindowState();
}

QToolButton *TitleBar::createWindowButton(const QString &iconPath, const QString &tooltip,
                                          const QString &objectName)
{
    auto *button = new QToolButton(this);
    button->setObjectName(objectName);
    button->setIcon(QIcon(iconPath));
    button->setIconSize(QSize(16, 16));
    button->setFixedSize(34, kBarHeight);
    button->setToolTip(tooltip);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

void TitleBar::addRightWidget(QWidget *widget)
{
    if (widget && m_rightLayout) {
        m_rightLayout->addWidget(widget);
    }
}

void TitleBar::toggleMaximize()
{
    if (!window()) {
        return;
    }
    if (window()->isMaximized()) {
        window()->showNormal();
    } else {
        window()->showMaximized();
    }
    updateWindowState();
}

void TitleBar::updateWindowState()
{
    if (!window() || !m_maxButton) {
        return;
    }
    const bool maximized = window()->isMaximized();
    m_maxButton->setIcon(QIcon(maximized ? QStringLiteral(":/icons/win-restore.svg")
                                         : QStringLiteral(":/icons/win-max.svg")));
    m_maxButton->setToolTip(maximized ? tr("还原") : tr("最大化"));
}

bool TitleBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == window() && event->type() == QEvent::WindowStateChange) {
        updateWindowState();
    }
    return QWidget::eventFilter(watched, event);
}

void TitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && window()) {
        m_dragging = true;
        m_dragOffset = event->globalPos() - window()->frameGeometry().topLeft();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TitleBar::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && window() && (event->buttons() & Qt::LeftButton) && !window()->isMaximized()) {
        window()->move(event->globalPos() - m_dragOffset);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TitleBar::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    QWidget::mouseReleaseEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        toggleMaximize();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

} // namespace ui
} // namespace miaolan
