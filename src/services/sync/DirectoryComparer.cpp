#include "services/sync/DirectoryComparer.h"

#include "infra/PathUtils.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QStringList>

#include <functional>

namespace miaolan {
namespace services {
namespace {

constexpr int kMaxDepth = 128;
constexpr int kMaxEntries = 200000;

struct SideItem {
    bool exists = false;
    bool isDir = false;
    qint64 size = 0;
    qint64 modifiedSecs = 0;
};

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool readSide(const QString &dirPath, bool includeHidden, QHash<QString, SideItem> *items,
              QString *error)
{
    QDir dir(dirPath);
    if (!dir.exists()) {
        return fail(error, QStringLiteral("目录不存在：%1").arg(dirPath));
    }
    if (!QFileInfo(dirPath).isReadable()) {
        return fail(error, QStringLiteral("目录不可读：%1").arg(dirPath));
    }
    const QFileInfoList list = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot
                                                     | QDir::Hidden | QDir::System,
                                                 QDir::Name);
    for (const QFileInfo &info : list) {
        const QString name = info.fileName();
        if (!includeHidden && name.startsWith(QLatin1Char('.'))) {
            continue;
        }
        SideItem item;
        item.exists = true;
        // 符号链接按普通文件参与比较，不作为目录展开，避免形成环路。
        item.isDir = info.isDir() && !info.isSymLink();
        item.size = item.isDir ? 0 : info.size();
        item.modifiedSecs = item.lastModified().toSecsSinceEpoch();
        items->insert(name, item);
    }
    return true;
}

bool appendLevel(const QString &leftDir, const QString &rightDir, const QString &prefix, int depth,
                 const domain::SyncOptions &options, QList<domain::SyncEntry> *entries,
                 QString *error)
{
    if (depth > kMaxDepth) {
        return fail(error, QStringLiteral("目录层级过深，已停止比较"));
    }
    QHash<QString, SideItem> leftItems;
    QHash<QString, SideItem> rightItems;
    if (!readSide(leftDir, options.includeHidden, &leftItems, error)) {
        return false;
    }
    if (!readSide(rightDir, options.includeHidden, &rightItems, error)) {
        return false;
    }

    QStringList names = leftItems.keys() + rightItems.keys();
    names.sort();
    names.removeDuplicates();

    for (const QString &name : names) {
        if (entries->size() >= kMaxEntries) {
            return fail(error, QStringLiteral("比较项目超过 %1 个，请缩小目录范围或关闭递归")
                                   .arg(kMaxEntries));
        }
        const SideItem left = leftItems.value(name);
        const SideItem right = rightItems.value(name);
        const QString relative = prefix.isEmpty() ? name : prefix + QLatin1Char('/') + name;

        domain::SyncEntry entry;
        entry.relativePath = relative;
        entry.leftExists = left.exists;
        entry.rightExists = right.exists;
        entry.leftIsDir = left.exists && left.isDir;
        entry.rightIsDir = right.exists && right.isDir;
        entry.isDir = entry.leftIsDir || entry.rightIsDir;
        entry.leftSize = left.exists ? left.size : 0;
        entry.rightSize = right.exists ? right.size : 0;
        entry.leftModifiedSecs = left.exists ? left.modifiedSecs : 0;
        entry.rightModifiedSecs = right.exists ? right.modifiedSecs : 0;

        if (left.exists && !right.exists) {
            entry.diff = domain::SyncDiff::LeftOnly;
        } else if (!left.exists && right.exists) {
            entry.diff = domain::SyncDiff::RightOnly;
        } else if (entry.leftIsDir != entry.rightIsDir) {
            entry.diff = domain::SyncDiff::Different;
        } else if (entry.leftIsDir && entry.rightIsDir) {
            entry.diff = domain::SyncDiff::Same;
        } else {
            const qint64 delta = left.modifiedSecs - right.modifiedSecs;
            const qint64 absDelta = delta < 0 ? -delta : delta;
            const bool sameMeta =
                left.size == right.size && absDelta <= options.timeToleranceSecs;
            entry.diff = sameMeta ? domain::SyncDiff::Same : domain::SyncDiff::Different;
        }
        entries->append(entry);

        if (options.recursive && entry.leftIsDir && entry.rightIsDir) {
            if (!appendLevel(path::child(leftDir, name), path::child(rightDir, name), relative,
                             depth + 1, options, entries, error)) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

bool DirectoryComparer::compare(const QString &leftRoot, const QString &rightRoot,
                                const domain::SyncOptions &options,
                                QList<domain::SyncEntry> *entries, QString *error)
{
    if (!entries) {
        return fail(error, QStringLiteral("比较结果输出参数为空"));
    }
    if (error) {
        error->clear();
    }
    entries->clear();
    if (leftRoot.isEmpty() || rightRoot.isEmpty()) {
        return fail(error, QStringLiteral("左右目录不能为空"));
    }
    if (options.timeToleranceSecs < 0) {
        return fail(error, QStringLiteral("时间容差不能为负数"));
    }
    if (!appendLevel(leftRoot, rightRoot, QString(), 0, options, entries, error)) {
        entries->clear();
        return false;
    }
    return true;
}

} // namespace services
} // namespace miaolan
