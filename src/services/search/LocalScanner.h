#pragma once

#include "domain/SearchModels.h"

#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>

class QFileInfo;

namespace miaolan {
namespace services {

class IndexStore;

struct ScanReport {
    int scanned = 0;   // 遍历并处理的条目数
    int changed = 0;   // 实际写入索引的变更数
    bool cancelled = false;
    QString error;
};

// 排除规则：默认跳过隐藏项（相对根目录的任一段以 '.' 开头），
// 并匹配默认排除名（.git/node_modules 等）或用户自定义模式。
class ExcludeMatcher
{
public:
    ExcludeMatcher() = default;
    explicit ExcludeMatcher(const QStringList &patterns);

    bool excluded(const QString &absPath, const QString &root) const;

private:
    struct Rule {
        QString pattern;
        bool hasWildcard = false;
        QRegularExpression regex;
    };
    QVector<Rule> m_rules;
};

// 本地根目录全量扫描（移植自秒搜）：逐目录遍历、增量写入（size/mtime 未变不写）、
// 清理已移除的根与不再存在的条目、可取消并汇报进度。同步接口，由调用方放到后台线程执行。
class LocalScanner
{
public:
    using ProgressFn = std::function<void(int scanned, const QString &currentDir)>;

    static QStringList defaultExcludes();

    ScanReport scan(IndexStore *store, const QStringList &roots, const QStringList &excludes,
                    const std::atomic_bool *cancel, const ProgressFn &progress) const;

    // 增量刷新单个目录的直接子项（inotify 变更后调用）；新出现的子目录会递归补全子树。
    bool refreshDirectory(IndexStore *store, qint64 sourceId, const QString &root,
                          const QString &dirPath, const QStringList &excludes,
                          const std::atomic_bool *cancel) const;

private:
    static domain::EntryRecord makeEntry(const QFileInfo &info, qint64 sourceId,
                                         const QString &root);
};

} // namespace services
} // namespace miaolan
