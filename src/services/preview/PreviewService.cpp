#include "services/preview/PreviewService.h"

#include "infra/PathUtils.h"
#include "infra/Runnable.h"
#include "services/filesystem/ArchiveNavigator.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/preview/PreviewProviders.h"

#include <QFileInfo>
#include <QMetaObject>
#include <QSet>
#include <QThreadPool>

namespace miaolan {
namespace services {

PreviewService::PreviewService(QObject *parent)
    : QObject(parent), m_alive(std::make_shared<std::atomic_bool>(true))
{
    qRegisterMetaType<domain::PreviewData>("miaolan::domain::PreviewData");
    m_pool = new QThreadPool(this);
    m_pool->setMaxThreadCount(1);
}

PreviewService::~PreviewService()
{
    m_alive->store(false);
    m_pool->clear();
    m_pool->waitForDone();
}

domain::PreviewData PreviewService::buildPreview(const QString &path)
{
    domain::PreviewData data;
    data.title = path::displayName(path);
    if (path.isEmpty()) {
        return data;
    }
    if (ArchiveNavigator::isArchivePath(path)) {
        return preview::makeArchiveEntryPreview(path);
    }
    const QFileInfo info(path);
    if (info.isDir()) {
        data.kind = domain::PreviewKind::Empty;
        data.message = QStringLiteral("文件夹");
        return data;
    }
    if (!info.exists()) {
        data.kind = domain::PreviewKind::Unsupported;
        data.message = QStringLiteral("文件不存在或无法访问");
        return data;
    }
    if (!info.isFile()) {
        data.kind = domain::PreviewKind::Unsupported;
        data.message = QStringLiteral("不支持预览该类型");
        return data;
    }

    const QString suffix = info.suffix().toLower();
    static const QSet<QString> kImages = {
        QStringLiteral("png"), QStringLiteral("jpg"),  QStringLiteral("jpeg"),
        QStringLiteral("gif"), QStringLiteral("bmp"),  QStringLiteral("webp"),
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("ico"),
        QStringLiteral("heic")};
    static const QSet<QString> kDocuments = {
        QStringLiteral("pdf"),  QStringLiteral("docx"), QStringLiteral("xlsx"),
        QStringLiteral("pptx"), QStringLiteral("odt"),  QStringLiteral("ods"),
        QStringLiteral("odp"),  QStringLiteral("doc"),  QStringLiteral("xls"),
        QStringLiteral("ppt")};

    if (kImages.contains(suffix)) {
        return preview::makeImagePreview(path);
    }
    if (kDocuments.contains(suffix)) {
        return preview::makeDocumentPreview(path, suffix);
    }
    if (ArchiveReader::isArchiveFileName(info.fileName())) {
        return preview::makeArchivePreview(path);
    }
    if (suffix == QStringLiteral("csv") || suffix == QStringLiteral("tsv")) {
        return preview::makeCsvPreview(path, suffix == QStringLiteral("tsv"));
    }
    if (suffix == QStringLiteral("md") || suffix == QStringLiteral("markdown")) {
        return preview::makeMarkdownPreview(path);
    }
    return preview::makeTextPreview(path);
}

void PreviewService::requestPreview(quint64 requestId, const QString &path)
{
    PreviewService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    m_pool->start(new infra::FunctionRunnable([self, alive, requestId, path]() {
        const auto data = std::make_shared<domain::PreviewData>(buildPreview(path));
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(
            self,
            [self, requestId, data]() { emit self->previewReady(requestId, *data); },
            Qt::QueuedConnection);
    }));
}

void PreviewService::requestPreviewRange(quint64 requestId, const QString &path, int firstPage,
                                         int lastPage)
{
    PreviewService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    m_pool->start(new infra::FunctionRunnable([self, alive, requestId, path, firstPage, lastPage]() {
        const auto data = std::make_shared<domain::PreviewData>(
            preview::makePdfPreviewRange(path, firstPage, lastPage));
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(
            self,
            [self, requestId, data]() { emit self->previewReady(requestId, *data); },
            Qt::QueuedConnection);
    }));
}

} // namespace services
} // namespace miaolan
