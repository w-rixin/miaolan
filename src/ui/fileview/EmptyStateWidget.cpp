#include "ui/fileview/EmptyStateWidget.h"

#include <QApplication>
#include <QFont>
#include <QPainter>
#include <QPalette>
#include <QPen>

namespace miaolan {
namespace ui {

EmptyStateWidget::EmptyStateWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void EmptyStateWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QPalette palette = QApplication::palette();
    const QColor muted = palette.color(QPalette::Disabled, QPalette::WindowText);
    const QColor border = palette.color(QPalette::Mid);

    const int cx = width() / 2;
    const int cy = height() / 2;
    const int iconW = 72;
    const int iconH = 54;
    const QRect iconRect(cx - iconW / 2, cy - iconH / 2 - 26, iconW, iconH);

    // 线条文件夹：外框 + 顶部标签凸起。
    painter.setPen(QPen(border, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    const int tabW = 26;
    const int tabH = 9;
    const QRect body(iconRect.left(), iconRect.top() + tabH, iconRect.width(),
                     iconRect.height() - tabH);
    painter.drawRoundedRect(body, 5, 5);
    painter.drawLine(iconRect.left() + 1, iconRect.top() + tabH,
                     iconRect.left() + tabW, iconRect.top() + tabH);
    painter.drawLine(iconRect.left() + tabW, iconRect.top() + tabH,
                     iconRect.left() + tabW + 7, iconRect.top() + 2);

    QFont font = painter.font();
    font.setPointSizeF(font.pointSizeF() + 2);
    painter.setFont(font);
    painter.setPen(muted);
    painter.drawText(rect().adjusted(0, cy - 4, 0, 0), Qt::AlignHCenter | Qt::AlignTop,
                     tr("此文件夹为空"));
}

} // namespace ui
} // miaolan
