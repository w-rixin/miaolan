#include "services/filesystem/DirectorySizeCounter.h"

#include "infra/Runnable.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMetaObject>

namespace miaolan {
namespace services {
namespace {

// 单目录最多计入的文件数，避免超大目录导致长时间占用线程。
constexpr int kMaxFiles = 200000;

qint64 scanDirectory(const QString &path)
{
    QDirIterator iterator(path,
                          QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                          QDirIterator::Subdirectories);
    qint64 total = 0;
    int count = 0;
    while (iterator.hasNext() && count < kMaxFiles) {
        const QFileInfo info = iterator.next();
        if (info.isFile()) {
            total += info.size();
            ++count;
        }
    }
    return total;
}

} // namespace

DirectorySizeCounter::DirectorySizeCounter(QObject *parent)
    : QObject(parent), m_alive(std::make_shared<std::atomic_bool>(true))
{
}

DirectorySizeCounter::~DirectorySizeCounter()
{
    m_alive->store(false);
}

quint64 DirectorySizeCounter::requestSize(const QString &path)
{
    const quint64 requestId = ++m_nextId;
    DirectorySizeCounter *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    infra::runInPool([self, alive, requestId, path]() {
        const qint64 bytes = scanDirectory(path);
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(
            self,
            [self, requestId, path, bytes]() { self->sizeReady(requestId, path, bytes); },
            Qt::QueuedConnection);
    });
    return requestId;
}

} // namespace services
} // namespace miaolan
