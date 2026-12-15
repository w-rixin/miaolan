#include "commands/PreviewController.h"

#include "services/preview/PreviewService.h"

namespace miaolan {
namespace commands {

PreviewController::PreviewController(services::PreviewService *service, QObject *parent)
    : QObject(parent), m_service(service)
{
    qRegisterMetaType<domain::PreviewData>("miaolan::domain::PreviewData");
    if (m_service) {
        connect(m_service, &services::PreviewService::previewReady, this,
                &PreviewController::onPreviewReady);
    }
}

void PreviewController::requestPreview(const QString &path)
{
    const quint64 sequence = ++m_sequence;
    m_currentPath = path;
    if (path.isEmpty() || !m_service) {
        emit previewUpdated(sequence, domain::PreviewData());
        return;
    }
    m_service->requestPreview(sequence, path);
}

void PreviewController::clear()
{
    ++m_sequence;
    m_currentPath.clear();
    emit previewUpdated(m_sequence, domain::PreviewData());
}

void PreviewController::onPreviewReady(quint64 requestId, const domain::PreviewData &data)
{
    if (requestId != m_sequence) {
        return;
    }
    emit previewUpdated(requestId, data);
}

} // namespace commands
} // namespace miaolan
