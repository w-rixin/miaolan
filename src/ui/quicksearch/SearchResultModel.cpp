#include "ui/quicksearch/SearchResultModel.h"

#include "domain/FileTypes.h"
#include "infra/FormatUtils.h"
#include "ui/fileview/IconProvider.h"

#include <QString>

#include <algorithm>

namespace miaolan {
namespace ui {
namespace {

domain::FileEntry toFileEntry(const domain::SearchResult &result)
{
    domain::FileEntry entry;
    entry.name = result.name;
    entry.isDir = result.isDir;
    entry.size = result.size;
    entry.modifiedSecs = result.mtime;
    return entry;
}

QString valueOf(const domain::SearchResult &result, const QString &key)
{
    if (key == QStringLiteral("name")) {
        return result.name;
    }
    if (key == QStringLiteral("path")) {
        return result.absPath;
    }
    if (key == QStringLiteral("size")) {
        return result.isDir ? QString() : infra::formatByteSize(result.size);
    }
    if (key == QStringLiteral("mtime")) {
        return infra::formatModifiedTime(result.mtime);
    }
    if (key == QStringLiteral("type")) {
        return domain::typeDescription(toFileEntry(result));
    }
    return QString();
}

int compareOf(const domain::SearchResult &a, const domain::SearchResult &b, const QString &key)
{
    if (key == QStringLiteral("size")) {
        if (a.isDir != b.isDir) {
            return a.isDir ? -1 : 1;
        }
        return a.size < b.size ? -1 : (a.size > b.size ? 1 : 0);
    }
    if (key == QStringLiteral("mtime")) {
        return a.mtime < b.mtime ? -1 : (a.mtime > b.mtime ? 1 : 0);
    }
    return valueOf(a, key).compare(valueOf(b, key), Qt::CaseInsensitive);
}

} // namespace

SearchResultModel::SearchResultModel(QObject *parent)
    : QAbstractTableModel(parent),
      m_columns({QStringLiteral("name"), QStringLiteral("path"), QStringLiteral("size"),
                 QStringLiteral("mtime"), QStringLiteral("type")})
{
}

QStringList SearchResultModel::availableColumns()
{
    return {QStringLiteral("name"), QStringLiteral("path"), QStringLiteral("size"),
            QStringLiteral("mtime"), QStringLiteral("type")};
}

QString SearchResultModel::columnTitle(const QString &key)
{
    if (key == QStringLiteral("name")) {
        return QStringLiteral("名称");
    }
    if (key == QStringLiteral("path")) {
        return QStringLiteral("路径");
    }
    if (key == QStringLiteral("size")) {
        return QStringLiteral("大小");
    }
    if (key == QStringLiteral("mtime")) {
        return QStringLiteral("修改时间");
    }
    if (key == QStringLiteral("type")) {
        return QStringLiteral("类型");
    }
    return QString();
}

void SearchResultModel::setColumns(const QStringList &keys)
{
    QStringList valid;
    const QStringList available = availableColumns();
    for (const QString &key : keys) {
        if (available.contains(key) && !valid.contains(key)) {
            valid.append(key);
        }
    }
    if (valid.isEmpty()) {
        valid = available;
    }
    if (valid == m_columns) {
        return;
    }
    beginResetModel();
    m_columns = valid;
    endResetModel();
}

int SearchResultModel::columnIndex(const QString &key) const
{
    return m_columns.indexOf(key);
}

void SearchResultModel::setResults(const QVector<domain::SearchResult> &results)
{
    beginResetModel();
    m_results = results;
    endResetModel();
}

void SearchResultModel::appendResults(const QVector<domain::SearchResult> &results)
{
    if (results.isEmpty()) {
        return;
    }
    const int first = m_results.size();
    const int last = first + results.size() - 1;
    beginInsertRows(QModelIndex(), first, last);
    m_results += results;
    endInsertRows();
}

int SearchResultModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_results.size();
}

int SearchResultModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_columns.size();
}

QVariant SearchResultModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_results.size()
        || index.column() < 0 || index.column() >= m_columns.size()) {
        return QVariant();
    }
    const domain::SearchResult &result = m_results.at(index.row());
    const QString key = m_columns.at(index.column());

    if (role == Qt::DisplayRole) {
        return valueOf(result, key);
    }
    if (role == Qt::DecorationRole && key == QStringLiteral("name")) {
        return iconFor(toFileEntry(result));
    }
    if (role == Qt::ToolTipRole) {
        return result.absPath;
    }
    if (role == Qt::TextAlignmentRole) {
        if (key == QStringLiteral("size") || key == QStringLiteral("mtime")) {
            return static_cast<int>(Qt::AlignVCenter | Qt::AlignRight);
        }
        return static_cast<int>(Qt::AlignVCenter | Qt::AlignLeft);
    }
    return QVariant();
}

QVariant SearchResultModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal
        || section < 0 || section >= m_columns.size()) {
        return QVariant();
    }
    return columnTitle(m_columns.at(section));
}

void SearchResultModel::sort(int column, Qt::SortOrder order)
{
    if (m_results.size() < 2 || column < 0 || column >= m_columns.size()) {
        return;
    }
    const bool ascending = order == Qt::AscendingOrder;
    const QString key = m_columns.at(column);
    std::stable_sort(m_results.begin(), m_results.end(),
                     [key, ascending](const domain::SearchResult &a,
                                      const domain::SearchResult &b) {
                         const int cmp = compareOf(a, b, key);
                         return ascending ? cmp < 0 : cmp > 0;
                     });
    emit layoutChanged();
}

domain::SearchResult SearchResultModel::resultAt(int row) const
{
    if (row < 0 || row >= m_results.size()) {
        return domain::SearchResult();
    }
    return m_results.at(row);
}

} // namespace ui
} // namespace miaolan
