#include "domain/SyncModels.h"

#include <QStringList>

namespace miaolan {
namespace domain {

bool isValidSyncDiff(SyncDiff diff)
{
    return diff == SyncDiff::Same || diff == SyncDiff::LeftOnly || diff == SyncDiff::RightOnly
           || diff == SyncDiff::Different;
}

bool isValidSyncAction(SyncAction action)
{
    return action == SyncAction::None || action == SyncAction::CopyToRight
           || action == SyncAction::CopyToLeft;
}

QString syncDiffTitle(SyncDiff diff)
{
    switch (diff) {
    case SyncDiff::Same:
        return QStringLiteral("相同");
    case SyncDiff::LeftOnly:
        return QStringLiteral("仅左侧");
    case SyncDiff::RightOnly:
        return QStringLiteral("仅右侧");
    case SyncDiff::Different:
        return QStringLiteral("不同");
    }
    return QString();
}

QString syncActionTitle(SyncAction action)
{
    switch (action) {
    case SyncAction::None:
        return QStringLiteral("不处理");
    case SyncAction::CopyToRight:
        return QStringLiteral("左 → 右");
    case SyncAction::CopyToLeft:
        return QStringLiteral("右 → 左");
    }
    return QString();
}

const char *syncDiffKey(SyncDiff diff)
{
    switch (diff) {
    case SyncDiff::Same:
        return "same";
    case SyncDiff::LeftOnly:
        return "leftOnly";
    case SyncDiff::RightOnly:
        return "rightOnly";
    case SyncDiff::Different:
        return "different";
    }
    return "";
}

bool syncDiffFromKey(const QString &key, SyncDiff *diff)
{
    if (key == QLatin1String("same")) {
        *diff = SyncDiff::Same;
        return true;
    }
    if (key == QLatin1String("leftOnly")) {
        *diff = SyncDiff::LeftOnly;
        return true;
    }
    if (key == QLatin1String("rightOnly")) {
        *diff = SyncDiff::RightOnly;
        return true;
    }
    if (key == QLatin1String("different")) {
        *diff = SyncDiff::Different;
        return true;
    }
    return false;
}

const char *syncActionKey(SyncAction action)
{
    switch (action) {
    case SyncAction::None:
        return "none";
    case SyncAction::CopyToRight:
        return "copyToRight";
    case SyncAction::CopyToLeft:
        return "copyToLeft";
    }
    return "";
}

bool syncActionFromKey(const QString &key, SyncAction *action)
{
    if (key == QLatin1String("none")) {
        *action = SyncAction::None;
        return true;
    }
    if (key == QLatin1String("copyToRight")) {
        *action = SyncAction::CopyToRight;
        return true;
    }
    if (key == QLatin1String("copyToLeft")) {
        *action = SyncAction::CopyToLeft;
        return true;
    }
    return false;
}

bool isSafeSyncRelativePath(const QString &path)
{
    if (path.isEmpty() || path.size() > 4096) {
        return false;
    }
    if (path.startsWith(QLatin1Char('/')) || path.endsWith(QLatin1Char('/'))) {
        return false;
    }
    if (path.contains(QChar(0))) {
        return false;
    }
    const QStringList segments = path.split(QLatin1Char('/'));
    for (const QString &segment : segments) {
        if (segment.isEmpty() || segment == QLatin1String(".") || segment == QLatin1String("..")) {
            return false;
        }
    }
    return true;
}

bool isSyncActionAllowed(const SyncEntry &entry, SyncAction action)
{
    if (!isValidSyncAction(action)) {
        return false;
    }
    if (action == SyncAction::None) {
        return true;
    }
    switch (entry.diff) {
    case SyncDiff::Same:
        return false;
    case SyncDiff::LeftOnly:
        return action == SyncAction::CopyToRight;
    case SyncDiff::RightOnly:
        return action == SyncAction::CopyToLeft;
    case SyncDiff::Different:
        return action == SyncAction::CopyToRight || action == SyncAction::CopyToLeft;
    }
    return false;
}

SyncAction defaultSyncAction(const SyncEntry &entry)
{
    switch (entry.diff) {
    case SyncDiff::Same:
        return SyncAction::None;
    case SyncDiff::LeftOnly:
        return SyncAction::CopyToRight;
    case SyncDiff::RightOnly:
        return SyncAction::CopyToLeft;
    case SyncDiff::Different:
        // 类型不一致（文件/文件夹互相对应）不自动覆盖，交给用户决定。
        if (entry.leftIsDir != entry.rightIsDir) {
            return SyncAction::None;
        }
        if (entry.leftModifiedSecs > entry.rightModifiedSecs) {
            return SyncAction::CopyToRight;
        }
        if (entry.rightModifiedSecs > entry.leftModifiedSecs) {
            return SyncAction::CopyToLeft;
        }
        return SyncAction::None;
    }
    return SyncAction::None;
}

void applyDefaultSyncActions(QList<SyncEntry> &entries)
{
    for (SyncEntry &entry : entries) {
        entry.action = defaultSyncAction(entry);
    }
}

} // namespace domain
} // namespace miaolan
