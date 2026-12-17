#include "ui/fileview/FileView.h"

#include <QApplication>
#include <QByteArray>
#include <QColor>
#include <QGraphicsEffect>
#include <QGraphicsOpacityEffect>
#include <QPalette>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QWidget>

namespace miaolan {
namespace ui {

void FileView::setupFade()
{
    m_fadeOverlay = new QWidget(this);
    m_fadeOverlay->setObjectName(QStringLiteral("navFadeOverlay"));
    m_fadeOverlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_fadeEffect = new QGraphicsOpacityEffect(m_fadeOverlay);
    m_fadeEffect->setOpacity(0.0);
    m_fadeOverlay->setGraphicsEffect(m_fadeEffect);
    m_fadeOverlay->setVisible(false);

    m_fadeAnimation = new QPropertyAnimation(m_fadeEffect, QByteArrayLiteral("opacity"), this);
    m_fadeAnimation->setDuration(140);
    m_fadeAnimation->setStartValue(0.45);
    m_fadeAnimation->setEndValue(0.0);
    connect(m_fadeAnimation, &QPropertyAnimation::finished, this, [this]() {
        if (m_fadeOverlay) {
            m_fadeOverlay->setVisible(false);
        }
    });
}

void FileView::setNavigateFade(bool enabled)
{
    m_navigateFade = enabled;
    if (!enabled && m_fadeOverlay) {
        m_fadeAnimation->stop();
        m_fadeOverlay->setVisible(false);
    }
}

void FileView::playNavigateFade()
{
    if (!m_navigateFade || !m_fadeOverlay || !m_stack) {
        return;
    }
    const QPalette palette = QApplication::palette();
    const QColor base = palette.color(QPalette::Base);
    m_fadeOverlay->setStyleSheet(
        QStringLiteral("background-color: rgb(%1, %2, %3);")
            .arg(base.red()).arg(base.green()).arg(base.blue()));
    m_fadeOverlay->setGeometry(m_stack->geometry());
    m_fadeOverlay->raise();
    m_fadeOverlay->setVisible(true);
    m_fadeAnimation->stop();
    m_fadeAnimation->start();
}

} // namespace ui
} // miaolan
