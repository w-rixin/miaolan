#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

namespace miaolan {
namespace domain {

enum class SourceType { Local = 0, Ftp = 1 };

struct SourceRecord {
    qint64 id = 0;
    SourceType type = SourceType::Local;
    QString uri;
    QString root;
    bool enabled = true;
    qint64 lastSync = 0;
    QString status;
};

// 远程索引源配置：把指定远程连接下的某个目录纳入快速检索索引。
struct RemoteIndexSource {
    QString connectionId;
    QString remotePath = QStringLiteral("/");
};

struct EntryRecord {
    qint64 id = 0;
    qint64 sourceId = 0;
    SourceType sourceType = SourceType::Local;
    qint64 parentId = 0;
    QString name;
    QString relPath;
    QString absPath;
    qint64 size = 0;
    qint64 mtime = 0;
    bool isDir = false;
};

struct SearchResult {
    qint64 id = 0;
    qint64 sourceId = 0;
    SourceType sourceType = SourceType::Local;
    QString name;
    QString absPath;
    qint64 size = 0;
    qint64 mtime = 0;
    bool isDir = false;
};

// 检索筛选条件：扩展名/类型分类/仅文件夹/限定目录前缀/大小与修改时间区间。
struct FilterSpec {
    QString extension;
    bool filterExtension = false;
    bool filterSourceType = false;
    SourceType sourceType = SourceType::Local;
    bool onlyFolders = false;
    // 类型快捷筛选：documents/sheets/slides/images/media/archives/folders/others。
    QString typeCategory;
    // 非空时只显示该目录及其子项，用于“在此目录下搜索”。
    QString pathPrefix;
    qint64 minSize = -1;
    qint64 maxSize = -1;
    qint64 minMtime = -1;
    qint64 maxMtime = -1;
    // 同时按文本文件内容匹配（需先在索引设置中开启内容索引）。
    bool searchContent = false;
};

// 待建立内容索引的本地文件条目。
struct ContentCandidate {
    qint64 entryId = 0;
    qint64 sourceId = 0;
    qint64 mtime = 0;
    QString absPath;
};

// 类型快捷筛选的分类代码（顺序即界面下拉顺序）：documents/sheets/slides/images/media/archives/folders/others。
// 空串表示“全部类型”；过滤、检索、浏览页类型筛选与归档校验共用这一份清单。
inline QStringList searchTypeCategories()
{
    return QStringList{
        QStringLiteral("documents"), QStringLiteral("sheets"), QStringLiteral("slides"),
        QStringLiteral("images"),    QStringLiteral("media"),  QStringLiteral("archives"),
        QStringLiteral("folders"),   QStringLiteral("others")
    };
}

// 仅当 category 为空或属于 searchTypeCategories() 时返回 true。
inline bool isValidTypeCategory(const QString &category)
{
    return category.isEmpty() || searchTypeCategories().contains(category);
}

enum class ChangeOp { Upsert = 1, RemovePath = 2, RemoveSource = 3 };

struct ChangeRecord {
    qint64 seq = 0;
    ChangeOp op = ChangeOp::Upsert;
    qint64 sourceId = 0;
    QString absPath;
};

} // namespace domain
} // namespace miaolan

Q_DECLARE_METATYPE(miaolan::domain::SearchResult)
Q_DECLARE_METATYPE(QVector<miaolan::domain::SearchResult>)
