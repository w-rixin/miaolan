#include "commands/FileActions.h"

#include "infra/PathUtils.h"
#include "services/filesystem/AttributeEditor.h"

namespace miaolan {
namespace commands {

bool FileActions::applyAttributes(const QStringList &paths, const domain::AttributeChanges &changes,
                                  int *succeeded, int *failed, QString *firstError,
                                  QString *error)
{
    if (error) {
        error->clear();
    }
    if (paths.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未选择要修改属性的项目");
        }
        return false;
    }
    QStringList editable;
    for (const QString &raw : paths) {
        if (isArchivePseudoPath(raw)) {
            if (error) {
                *error = QStringLiteral("压缩包内项目为只读，不支持修改属性");
            }
            return false;
        }
        editable.append(path::clean(raw));
    }
    return services::AttributeEditor::apply(editable, changes, succeeded, failed, firstError,
                                            error);
}

} // namespace commands
} // namespace miaolan
