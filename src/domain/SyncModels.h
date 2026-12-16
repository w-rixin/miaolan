#pragma once

#include <QList>
#include <QString>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 单个相对路径在左右两侧的比较差异。
enum class SyncDiff {
    Same = 0,
    LeftOnly = 1,
    RightOnly = 2,
    Different = 3,
};

// 用户为某一条目勾选的同步动作；默认不处理，避免误动数据。
enum class SyncAction {
    None = 0,
    CopyToRight = 1,
    CopyToLeft = 2,
};

struct SyncOptions {
    bool recursive = true;
    bool includeHidden = false;
    qint64 timeToleranceSecs = 2;
};

struct SyncEntry {
    QString relativePath; // 相对根目录的 POSIX 风格路径，使用 '/' 分隔
    bool isDir = false;
    bool leftExists = false;
    bool rightExists = false;
    bool leftIsDir = false;
    bool rightIsDir = false;
    qint64 leftSize = 0;
    qint64 rightSize = 0;
    qint64 leftModifiedSecs = 0;
    qint64 rightModifiedSecs = 0;
    SyncDiff diff = SyncDiff::Same;
    SyncAction action = SyncAction::None;
};

bool isValidSyncDiff(SyncDiff diff);
bool isValidSyncAction(SyncAction action);

QString syncDiffTitle(SyncDiff diff);
QString syncActionTitle(SyncAction action);

const char *syncDiffKey(SyncDiff diff);
bool syncDiffFromKey(const QString &key, SyncDiff *diff);
const char *syncActionKey(SyncAction action);
bool syncActionFromKey(const QString &key, SyncAction *action);

// 校验相对路径安全：非空、不以 '/' 开头或结尾、无空段、无 "." / ".."、无 NUL、长度受限。
bool isSafeSyncRelativePath(const QString &path);

// 该动作是否适用于此条目的差异类型（Same 只能不处理；仅左存在不能向左侧复制...）。
bool isSyncActionAllowed(const SyncEntry &entry, SyncAction action);

// 默认建议动作：仅一侧存在则复制到另一侧；两侧都有时按修改时间较新者覆盖；
// 类型冲突或修改时间相同不自动处理。
SyncAction defaultSyncAction(const SyncEntry &entry);

// 为全部条目重置为默认建议动作。
void applyDefaultSyncActions(QList<SyncEntry> &entries);

} // namespace domain
} // namespace miaolan
