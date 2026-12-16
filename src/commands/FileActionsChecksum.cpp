#include "commands/FileActions.h"

#include "infra/Checksum.h"
#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveNavigator.h"

namespace miaolan {
namespace commands {

bool FileActions::checksums(const QString &path, infra::ChecksumValues *out,
                            QVector<infra::SidecarCheck> *checks, QString *error)
{
    const QString cleaned = path::clean(path);
    if (services::ArchiveNavigator::isArchivePath(cleaned)) {
        if (error) {
            *error = QStringLiteral("压缩包内文件为只读，请先解压后再计算摘要");
        }
        return false;
    }
    infra::ChecksumValues values;
    if (!infra::computeChecksums(cleaned, &values, error)) {
        return false;
    }
    if (out) {
        *out = values;
    }
    if (checks) {
        *checks = infra::checkSidecars(cleaned, values);
    }
    return true;
}

} // namespace commands
} // namespace miaolan
