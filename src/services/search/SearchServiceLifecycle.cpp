#include "services/search/SearchService.h"

#include "platform/linux/InotifyTreeWatcher.h"
#include "services/search/IndexStore.h"

#include <QThreadPool>

namespace miaolan {
namespace services {

// 停机顺序：先置停止标志并停止目录监听，再终止各后台线程池在途任务，避免回调访问已析构成员。
SearchService::~SearchService()
{
    m_alive->store(false);
    if (m_scanCancel) {
        m_scanCancel->store(true);
    }
    if (m_watcher) {
        m_watcher->stop();
    }
    for (const auto &cancel : m_remoteCancels) {
        if (cancel) {
            cancel->store(true);
        }
    }
    if (m_remotePool) {
        m_remotePool->clear();
        m_remotePool->waitForDone();
    }
    if (m_writePool) {
        m_writePool->clear();
        m_writePool->waitForDone();
    }
    if (m_queryPool) {
        m_queryPool->clear();
        m_queryPool->waitForDone();
    }
}

} // namespace services
} // namespace miaolan
