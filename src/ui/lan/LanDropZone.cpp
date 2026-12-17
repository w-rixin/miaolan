#include "ui/lan/LanDropZone.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QLabel>
#include <QMimeData>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

LanDropZone::LanDropZone(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("lanDropZone"));
    setFrameShape(QFrame::StyledPanel);
    setAcceptDrops(true);
    setMinimumHeight(96);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);

    m_hint = new QLabel(this);
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setWordWrap(true);
    setHint(QStringLiteral("把文件或文件夹拖到这里，然后点「发送」"));
    layout->addWidget(m_hint, 1);

    auto *send = new QPushButton(tr("发送到选中设备"), this);
    send->setObjectName(QStringLiteral("lanSendButton"));
    connect(send, &QPushButton::clicked, this, &LanDropZone::sendRequested);
    layout->addWidget(send);
}

void LanDropZone::setHint(const QString &text)
{
    m_hint->setText(text);
}

void LanDropZone::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData() && event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void LanDropZone::dropEvent(QDropEvent *event)
{
    if (!event->mimeData()) {
        return;
    }
    QStringList incoming;
    const QList<QUrl> urls = event->mimeData()->urls();
    for (const QUrl &url : urls) {
        const QString local = url.toLocalFile();
        if (!local.isEmpty()) {
            incoming.append(local);
        }
    }
    if (incoming.isEmpty()) {
        return;
    }
    m_paths = incoming;
    setHint(tr("待发送 %1 项：\n%2").arg(incoming.size()).arg(incoming.first()));
    event->acceptProposedAction();
    emit pathsDropped(incoming);
}

void LanDropZone::clear()
{
    m_paths.clear();
    setHint(QStringLiteral("把文件或文件夹拖到这里，然后点「发送」"));
}

} // namespace ui
} // namespace miaolan
