#include "ui/widgets/ToastWidget.h"

#include <QFontMetrics>
#include <QGraphicsOpacityEffect>
#include <QPaintEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QTimer>

namespace miaolan {
namespace ui {

namespace {

constexpr int kMaxTextWidth = 480;
constexpr int kPadX = 14;
constexpr int kPadY = 7;

} // namespace

ToastWidget::ToastWidget(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("toastWidget"));
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    m_opacity = new QGraphicsOpacityEffect(this);
    m_opacity->setOpacity(1.0);
    setGraphicsEffect(m_opacity);
    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(2600);
    connect(m_hideTimer, &QTimer::timeout, this, &ToastWidget::fadeOut);
    hide();
}

void ToastWidget::showMessage(const QString &text)
{
    const QFontMetrics metrics(font());
    m_text = metrics.elidedText(text, Qt::ElideRight, kMaxTextWidth);
    const int textWidth = metrics.horizontalAdvance(m_text);
    resize(textWidth + 2 * kPadX, metrics.height() + 2 * kPadY);
    reposition();
    if (m_opacity) {
        m_opacity->setOpacity(1.0);
    }
    show();
    raise();
    m_hideTimer->start();
}

void ToastWidget::reposition()
{
    QWidget *host = parentWidget();
    if (!host) {
        return;
    }
    const int x = (host->width() - width()) / 2;
    const int y = host->height() - height() - 26;
    move(qMax(0, x), qMax(0, y));
}

void ToastWidget::fadeOut()
{
    if (!m_opacity) {
        hide();
        return;
    }
    auto *animation = new QPropertyAnimation(m_opacity, "opacity", this);
    animation->setDuration(280);
    animation->setStartValue(m_opacity->opacity());
    animation->setEndValue(0.0);
    connect(animation, &QPropertyAnimation::finished, this, [this]() {
        hide();
        if (m_opacity) {
            m_opacity->setOpacity(1.0);
        }
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void ToastWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(30, 30, 30, 215));
    painter.drawRoundedRect(rect(), 10, 10);
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(font());
    painter.drawText(rect(), Qt::AlignCenter, m_text);
}

} // namespace ui
} // namespace miaolan
