#include "ui/fileview/FileListModel.h"

#include "commands/MetadataController.h"
#include "domain/FileEntry.h"
#include "domain/FileMetadata.h"
#include "infra/PathUtils.h"

namespace miaolan {
namespace ui {

void FileListModel::setMetadataController(commands::MetadataController *metadata)
{
    m_metadata = metadata;
    refreshMetadata();
}

void FileListModel::refreshMetadata()
{
    if (m_rows.isEmpty()) {
        return;
    }
    emit dataChanged(index(0, 0), index(m_rows.size() - 1, columnCount() - 1),
                     QVector<int>{Qt::DisplayRole, Qt::ForegroundRole, Qt::ToolTipRole,
                                  MetadataRatingRole, MetadataTagsRole, MetadataColorRole,
                                  MetadataDescriptionRole});
}

domain::FileMetadata FileListModel::metadataFor(const domain::FileEntry &entry) const
{
    if (!m_metadata || m_directoryPath.isEmpty()) {
        return domain::FileMetadata();
    }
    return m_metadata->metadataFor(path::child(m_directoryPath, entry.name));
}

} // namespace ui
} // namespace miaolan
