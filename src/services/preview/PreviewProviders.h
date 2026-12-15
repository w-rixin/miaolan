#pragma once

#include "domain/PreviewData.h"

#include <QString>

namespace miaolan {
namespace services {
namespace preview {

domain::PreviewData makeTextPreview(const QString &path);
domain::PreviewData makeImagePreview(const QString &path);
domain::PreviewData makeDocumentPreview(const QString &path, const QString &suffix);
domain::PreviewData makeArchivePreview(const QString &path);

} // namespace preview
} // namespace services
} // namespace miaolan
