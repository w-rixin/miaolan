#include "services/search/DuplicateFinder.h"

#include "infra/Runnable.h"
#include "services/search/LocalScanner.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMap>
#include <QMetaObject>
#include <QStringList>
#include <QThreadPool>

#include <algorithm>
#include <functional>

namespace miaolan {
namespace services {
namespace {

struct CandidateFile {
    QString absPath;
    qint64 size = 0;
    qint64 mtime = 0;
};

void postMain(QObject *context, const std::shared_ptr<std::atomic_bool> &alive,
              std::function<void()> fn)
{
    if (!alive || !alive->load()) {
        return;
    }
    QMetaObject::invokeMethod(
        context, [alive, fn]() { if (alive->load()) { fn(); } }, Qt::QueuedConnection);
}

bool isNestedPath(const QString &path, const QString &parent)
{
    if (path == parent) {
        return true;
    }
    if (parent == QStringLiteral("/")) {
        return path.startsWith(parent);
    }
    return path.startsWith(parent + QLatin1Char('/'));
}

// 规范根目录：去空/去重，并移除被其他根目录包含的子目录，避免同一文件被扫描两次。
QStringList normalizeRoots(const QStringList &roots)
{
    QStringList canonical;
    for (const QString &raw : roots) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        const QString path = QDir(trimmed).canonicalPath();
        if (!path.isEmpty() && !canonical.contains(path)) {
            canonical.append(path);
        }
    }
    QStringList result;
    for (const QString &path : canonical) {
        bool nested = false;
        for (const QString &other : canonical) {
            if (other != path && isNestedPath(path, other)) {
                nested = true;
                break;
            }
        }
        if (!nested) {
            result.append(path);
        }
    }
    return result;
}

// 计算文件哈希；headOnly 只读前 kHeadBytes 字节。不可读返回空串，取消时置 *cancelled。
QString hashFile(const QString &absPath, bool headOnly, const std::atomic_bool *cancel,
                 bool *cancelled)
{
    QFile file(absPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    qint64 remaining = headOnly ? DuplicateFinder::kHeadBytes : -1;
    const qint64 chunkSize = static_cast<qint64>(sizeof(char) * 65536);
    char buffer[65536];
    while (!cancel->load()) {
        const qint64 want =
            remaining < 0 ? chunkSize : qMin<qint64>(remaining, chunkSize);
        if (want <= 0) {
            break;
        }
        const qint64 got = file.read(buffer, want);
        if (got < 0) {
            return QString();
        }
        if (got == 0) {
            break;
        }
        hash.addData(buffer, static_cast<int>(got));
        if (remaining > 0) {
            remaining -= got;
        }
    }
    if (cancel->load()) {
        if (cancelled) {
            *cancelled = true;
        }
        return QString();
    }
    return QString::fromLatin1(hash.result().toHex());
}

void appendGroup(const qint64 size, const QString &hash,
                 const QVector<CandidateFile> &files,
                 QVector<domain::DuplicateGroup> *groups)
{
    domain::DuplicateGroup group;
    group.size = size;
    group.hash = hash;
    group.files.reserve(files.size());
    for (const CandidateFile &file : files) {
        domain::DuplicateFile duplicate;
        duplicate.absPath = file.absPath;
        duplicate.size = file.size;
        duplicate.mtime = file.mtime;
        group.files.append(duplicate);
    }
    std::sort(group.files.begin(), group.files.end(),
              [](const domain::DuplicateFile &a, const domain::DuplicateFile &b) {
                  return a.absPath < b.absPath;
              });
    groups->append(group);
}

} // namespace

DuplicateFinder::DuplicateFinder(QObject *parent)
    : QObject(parent),
      m_alive(std::make_shared<std::atomic_bool>(true)),
      m_cancel(std::make_shared<std::atomic_bool>(false)),
      m_running(std::make_shared<std::atomic_bool>(false))
{
    qRegisterMetaType<domain::DuplicateGroup>("miaolan::domain::DuplicateGroup");
    qRegisterMetaType<QVector<domain::DuplicateGroup>>(
        "QVector<miaolan::domain::DuplicateGroup>");
    m_pool = new QThreadPool(this);
    m_pool->setMaxThreadCount(1);
}

DuplicateFinder::~DuplicateFinder()
{
    m_alive->store(false);
    m_cancel->store(true);
    if (m_pool) {
        m_pool->clear();
        m_pool->waitForDone();
    }
}

bool DuplicateFinder::isRunning() const
{
    return m_running->load();
}

void DuplicateFinder::cancel()
{
    m_cancel->store(true);
}

quint64 DuplicateFinder::start(const domain::DuplicateQuery &query)
{
    const quint64 requestId = ++m_nextId;
    if (m_running->load()) {
        emit failed(requestId, QStringLiteral("已有重复文件查找任务在进行中"));
        return requestId;
    }
    const QStringList roots = normalizeRoots(query.roots);
    if (roots.isEmpty()) {
        emit failed(requestId, QStringLiteral("请先选择要查找的目录"));
        return requestId;
    }
    for (const QString &root : roots) {
        const QFileInfo info(root);
        if (!info.exists() || !info.isDir()) {
            emit failed(requestId, QStringLiteral("目录不存在或不可读：%1").arg(root));
            return requestId;
        }
    }

    domain::DuplicateQuery cleaned = query;
    cleaned.roots = roots;
    m_cancel->store(false);
    m_running->store(true);
    DuplicateFinder *self = this;
    m_pool->start(new infra::FunctionRunnable(
        [self, requestId, cleaned]() { self->performQuery(requestId, cleaned); }));
    return requestId;
}

void DuplicateFinder::performQuery(quint64 requestId, const domain::DuplicateQuery &query)
{
    DuplicateFinder *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    const std::shared_ptr<std::atomic_bool> cancel = m_cancel;
    QElapsedTimer timer;
    timer.start();

    const QStringList excludes =
        query.excludes.isEmpty() ? LocalScanner::defaultExcludes() : query.excludes;
    const ExcludeMatcher matcher(excludes);
    const qint64 minSize = query.minSize > 0 ? query.minSize : 0;
    const int maxFiles = query.maxFiles > 0 ? query.maxFiles : 200000;

    // 第一阶段：递归收集文件并按大小分组。
    QMap<qint64, QVector<CandidateFile>> sizeGroups;
    int scannedFiles = 0;
    bool cancelled = false;
    bool limitReached = false;
    for (const QString &root : query.roots) {
        if (cancelled || limitReached) {
            break;
        }
        QStringList stack;
        stack.append(root);
        while (!stack.isEmpty() && !cancelled && !limitReached) {
            if (cancel->load()) {
                cancelled = true;
                break;
            }
            const QString dir = stack.takeLast();
            QDir directory(dir);
            if (!directory.exists()) {
                continue;
            }
            const QFileInfoList infos = directory.entryInfoList(
                QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                QDir::Name);
            for (const QFileInfo &info : infos) {
                if (cancel->load()) {
                    cancelled = true;
                    break;
                }
                const QString absPath = info.absoluteFilePath();
                if (matcher.excluded(absPath, root)) {
                    continue;
                }
                if (info.isDir()) {
                    if (!info.isSymLink()) {
                        stack.append(absPath); // 符号链接目录不跟进，避免目录环
                    }
                    continue;
                }
                if (info.isSymLink()) {
                    continue; // 符号链接文件不参与，避免同一内容被重复计数
                }
                const qint64 size = info.size();
                if (size < minSize) {
                    continue;
                }
                if (scannedFiles >= maxFiles) {
                    limitReached = true;
                    break;
                }
                CandidateFile candidate;
                candidate.absPath = absPath;
                candidate.size = size;
                candidate.mtime = info.lastModified().toSecsSinceEpoch();
                sizeGroups[size].append(candidate);
                ++scannedFiles;
                if (scannedFiles % kProgressInterval == 0) {
                    const QString current = absPath;
                    postMain(self, alive, [self, requestId, scannedFiles, current]() {
                        emit self->progress(requestId, scannedFiles, 0, current);
                    });
                }
            }
        }
    }

    QVector<domain::DuplicateGroup> groups;
    if (!cancelled) {
        int candidateFiles = 0;
        for (auto it = sizeGroups.constBegin(); it != sizeGroups.constEnd(); ++it) {
            if (it.value().size() >= 2) {
                candidateFiles += it.value().size();
            }
        }
        // 第二阶段：只处理大小相同的组（≥2 个文件），先比前 4KB 哈希。
        int hashed = 0;
        for (auto it = sizeGroups.constBegin();
             it != sizeGroups.constEnd() && !cancelled; ++it) {
            const QVector<CandidateFile> &sameSize = it.value();
            if (sameSize.size() < 2) {
                continue;
            }
            const qint64 size = it.key();
            QHash<QString, QVector<CandidateFile>> headGroups;
            for (const CandidateFile &file : sameSize) {
                if (cancel->load()) {
                    cancelled = true;
                    break;
                }
                bool hashCancelled = false;
                const QString head = hashFile(file.absPath, true, cancel.get(), &hashCancelled);
                if (hashCancelled) {
                    cancelled = true;
                    break;
                }
                if (head.isEmpty()) {
                    continue; // 不可读文件跳过
                }
                headGroups[head].append(file);
                ++hashed;
                if (hashed % kProgressInterval == 0) {
                    const QString current = file.absPath;
                    postMain(self, alive, [self, requestId, hashed, candidateFiles, current]() {
                        emit self->progress(requestId, hashed, candidateFiles, current);
                    });
                }
            }
            // 第三阶段：头哈希相同的组内，超过 4KB 的文件再比完整 SHA-256。
            for (auto hit = headGroups.constBegin();
                 hit != headGroups.constEnd() && !cancelled; ++hit) {
                if (hit.value().size() < 2) {
                    continue;
                }
                QHash<QString, QVector<CandidateFile>> fullGroups;
                for (const CandidateFile &file : hit.value()) {
                    if (cancel->load()) {
                        cancelled = true;
                        break;
                    }
                    QString full;
                    if (size <= kHeadBytes) {
                        full = hit.key(); // 文件不超过 4KB 时头哈希即全文哈希
                    } else {
                        bool hashCancelled = false;
                        full = hashFile(file.absPath, false, cancel.get(), &hashCancelled);
                        if (hashCancelled) {
                            cancelled = true;
                            break;
                        }
                    }
                    if (full.isEmpty()) {
                        continue;
                    }
                    fullGroups[full].append(file);
                }
                for (auto fit = fullGroups.constBegin(); fit != fullGroups.constEnd(); ++fit) {
                    if (fit.value().size() < 2) {
                        continue;
                    }
                    appendGroup(size, fit.key(), fit.value(), &groups);
                }
            }
        }
    }

    std::sort(groups.begin(), groups.end(),
              [](const domain::DuplicateGroup &a, const domain::DuplicateGroup &b) {
                  if (a.size != b.size) {
                      return a.size > b.size;
                  }
                  return a.hash < b.hash;
              });

    const qint64 elapsed = timer.elapsed();
    m_running->store(false);
    postMain(self, alive, [self, requestId, groups, scannedFiles, cancelled, elapsed]() {
        emit self->finished(requestId, groups, scannedFiles, cancelled, elapsed);
    });
}

} // namespace services
} // namespace miaolan
