#include "commands/FileActions.h"

#include "infra/PathUtils.h"
#include "services/image/ImageConverter.h"

namespace miaolan {
namespace commands {

bool FileActions::convertImages(const QStringList &paths,
                                const domain::ImageConvertOptions &options, int *succeeded,
                                int *failed, QString *firstError, QString *error)
{
    if (error) {
        error->clear();
    }
    if (paths.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未选择要转换的图片");
        }
        return false;
    }
    QStringList sources;
    for (const QString &raw : paths) {
        if (isArchivePseudoPath(raw)) {
            if (error) {
                *error = QStringLiteral("压缩包内项目为只读，请先解压后再转换");
            }
            return false;
        }
        sources.append(path::clean(raw));
    }
    return services::ImageConverter::convert(sources, options, succeeded, failed, firstError,
                                             error);
}

} // namespace commands
} // namespace miaolan
