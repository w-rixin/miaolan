#include "services/search/SearchService.h"

#include "infra/Runnable.h"
#include "services/search/ContentIndexer.h"
#include "services/search/IndexStore.h"
#include "services/search/LocalScanner.h"

#include <QMetaObject>
#include <QThreadPool>
#include <QTimer>

namespace miaolan {
namespace services {

QStringList SearchService::defaultExcludes()
{
    return LocalScanner::defaultExcludes();
}

void SearchService::initContentTimer()
{
    // 文件变更后防抖补齐内容索引，避免每个 inotify 事件都触发一次全量候选扫描。
    m_contentTimer = new QTimer(this);
    m_contentTimer->setSingleShot(true);
    m_contentTimer->setInterval(1500);
    connect(m_contentTimer, &QTimer::timeout, this, [this]() {
        if (!m_store || !m_contentEnabled->load()) {
            return;
        }
        SearchService *self = this;
        const std::shared_ptr<std::atomic_bool> alive = m_alive;
        enqueueWrite([self, alive]() {
            if (!alive->load() || !self->m_contentEnabled->load() || !self->m_store) {
                return;
            }
            ContentIndexer::indexPending(self->m_store.get(), self->m_scanCancel.get());
        });
    });
}

void SearchService::setContentIndexing(bool enabled)
{
    if (!m_contentEnabled) {
        return;
    }
    if (m_contentEnabled->load() == enabled) {
        return;
    }
    m_contentEnabled->store(enabled);
    if (!enabled) {
        return;
    }
    SearchService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    enqueueWrite([self, alive]() {
        if (!alive->load() || !self->m_contentEnabled->load() || !self->m_store) {
            return;
        }
        ContentIndexer::indexPending(self->m_store.get(), self->m_scanCancel.get());
    });
}

bool SearchService::isContentIndexing() const
{
    return m_contentEnabled && m_contentEnabled->load();
}

} // namespace services
} // namespace miaolan
