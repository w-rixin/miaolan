#include "ui/mainwindow/FlatMenuBar.h"

#include "ui/UiMetrics.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QMenu>
#include <QRegularExpression>
#include <QToolButton>

namespace miaolan {
namespace ui {
namespace {

// "文件(&F)" → "文件(F)"：平铺按钮显示菜单名与括号助记键，与常见桌面菜单一致。
QString displayTitle(const QString &title)
{
    QString text = title;
    static const QRegularExpression suffix(QStringLiteral("\\(&([A-Za-z0-9])\\)"));
    text.replace(suffix, QStringLiteral("(\\1)"));
    text.remove(QLatin1Char('&'));
    return text.trimmed();
}

} // namespace

FlatMenuBar::FlatMenuBar(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("flatMenuBar"));
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
}

QMenu *FlatMenuBar::addMenu(const QString &title)
{
    return appendMenu(title);
}

QMenu *FlatMenuBar::addMenu(const QIcon &icon, const QString &title)
{
    Q_UNUSED(icon);
    return appendMenu(title);
}

QMenu *FlatMenuBar::appendMenu(const QString &title)
{
    auto *menu = new QMenu(this);
    menu->setTitle(displayTitle(title));
    auto *button = new QToolButton(this);
    button->setObjectName(QStringLiteral("flatMenuButton"));
    button->setText(displayTitle(title));
    button->setMenu(menu);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setAutoRaise(true);
    button->setFixedHeight(kBarHeight);
    button->setFocusPolicy(Qt::NoFocus);
    m_layout->addWidget(button);
    return menu;
}

} // namespace ui
} // namespace miaolan
