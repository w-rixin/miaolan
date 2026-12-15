#include "ui/fileview/MetadataVisuals.h"

#include <QFont>
#include <QPainter>
#include <QPixmap>
#include <QRectF>
#include <QtGlobal>

namespace miaolan {
namespace ui {

QColor metadataColor(const QString &key)
{
    if (key == QStringLiteral("red")) {
        return QColor(0xc0, 0x39, 0x2b);
    }
    if (key == QStringLiteral("orange")) {
        return QColor(0xd3, 0x54, 0x00);
    }
    if (key == QStringLiteral("yellow")) {
        return QColor(0xb7, 0x95, 0x0b);
    }
    if (key == QStringLiteral("green")) {
        return QColor(0x1e, 0x84, 0x49);
    }
    if (key == QStringLiteral("blue")) {
        return QColor(0x1f, 0x61, 0x8d);
    }
    if (key == QStringLiteral("purple")) {
        return QColor(0x7d, 0x3c, 0x98);
    }
    return QColor();
}

QIcon metadataColorIcon(const QString &key)
{
    const QColor color = metadataColor(key);
    if (!color.isValid()) {
        return QIcon();
    }
    QPixmap pixmap(14, 14);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(color);
    painter.setPen(color.darker(130));
    painter.drawRoundedRect(QRectF(1.5, 1.5, 11.0, 11.0), 2.5, 2.5);
    painter.end();
    return QIcon(pixmap);
}

QString metadataColorLabel(const QString &key)
{
    if (key == QStringLiteral("red")) {
        return QStringLiteral("红色");
    }
    if (key == QStringLiteral("orange")) {
        return QStringLiteral("橙色");
    }
    if (key == QStringLiteral("yellow")) {
        return QStringLiteral("黄色");
    }
    if (key == QStringLiteral("green")) {
        return QStringLiteral("绿色");
    }
    if (key == QStringLiteral("blue")) {
        return QStringLiteral("蓝色");
    }
    if (key == QStringLiteral("purple")) {
        return QStringLiteral("紫色");
    }
    return QStringLiteral("无颜色");
}

QString metadataStars(int rating)
{
    const int clamped = qBound(0, rating, 5);
    if (clamped <= 0) {
        return QString();
    }
    QString text;
    for (int i = 0; i < clamped; ++i) {
        text.append(QChar(0x2605));
    }
    return text;
}

QString metadataTooltip(const QString &title, const domain::FileMetadata &meta)
{
    QString tip = title;
    if (!meta.tags.isEmpty()) {
        tip += QChar(10);
        tip += QStringLiteral("标签：") + meta.tags.join(QStringLiteral("、"));
    }
    if (meta.rating > 0) {
        tip += QChar(10);
        tip += QStringLiteral("星级：") + metadataStars(meta.rating);
    }
    if (!meta.color.isEmpty()) {
        tip += QChar(10);
        tip += QStringLiteral("颜色：") + metadataColorLabel(meta.color);
    }
    if (!meta.description.isEmpty()) {
        tip += QChar(10);
        tip += QStringLiteral("描述：") + meta.description;
    }
    return tip;
}

} // namespace ui
} // namespace miaolan
