#include "commands/TabPreviewController.h"

#include "domain/RemoteModels.h"
#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveNavigator.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>

namespace miaolan {
namespace commands {

QString TabPreviewController::tooltipFor(const QString &path, int maxItems)
{
    if (path.isEmpty() || domain::isRemoteTabPath(path)
        || services::ArchiveNavigator::isArchivePath(path)) {
        return QString();
    }
    QDir dir(path);
    if (!dir.exists()) {
        return QString();
    }
    const QString name = miaolan::path::displayName(path);
    QFileInfoList list =
        dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot,
                          QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
    const int total = list.size();
    if (list.size() > maxItems) {
        list = list.mid(0, maxItems);
    }

    QString html = QStringLiteral("<b>%1</b>").arg(name.toHtmlEscaped());
    html += QStringLiteral("<br/><span style='color:#888;'>%1 项</span>")
                .arg(total);
    for (const QFileInfo &info : list) {
        const QString itemName = info.fileName().toHtmlEscaped();
        html += info.isDir() ? QStringLiteral("<br/>[目录] %1").arg(itemName)
                             : QStringLiteral("<br/>[文件] %1").arg(itemName);
    }
    if (total > list.size()) {
        html += QStringLiteral("<br/><span style='color:#888;'>… 还有 %1 项</span>")
                    .arg(total - list.size());
    }
    return html;
}

} // namespace commands
} // namespace miaolan
