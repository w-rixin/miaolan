#include "commands/FindToolsController.h"

#include "services/search/DuplicateFinder.h"
#include "services/search/LocalScanner.h"
#include "services/search/RecursiveFinder.h"

namespace miaolan {
namespace commands {

FindToolsController::FindToolsController(QObject *parent)
    : QObject(parent),
      m_recursive(new services::RecursiveFinder(this)),
      m_duplicate(new services::DuplicateFinder(this))
{
    connect(m_recursive, &services::RecursiveFinder::batchReady, this,
            &FindToolsController::recursiveBatch);
    connect(m_recursive, &services::RecursiveFinder::finished, this,
            &FindToolsController::recursiveFinished);
    connect(m_recursive, &services::RecursiveFinder::failed, this,
            &FindToolsController::recursiveFailed);

    connect(m_duplicate, &services::DuplicateFinder::progress, this,
            &FindToolsController::duplicateProgress);
    connect(m_duplicate, &services::DuplicateFinder::finished, this,
            &FindToolsController::duplicateFinished);
    connect(m_duplicate, &services::DuplicateFinder::failed, this,
            &FindToolsController::duplicateFailed);
}

FindToolsController::~FindToolsController() = default;

QStringList FindToolsController::defaultExcludes()
{
    return services::LocalScanner::defaultExcludes();
}

quint64 FindToolsController::startRecursive(const domain::RecursiveQuery &query)
{
    return m_recursive ? m_recursive->start(query) : 0;
}

void FindToolsController::cancelRecursive()
{
    if (m_recursive) {
        m_recursive->cancel();
    }
}

bool FindToolsController::isRecursiveRunning() const
{
    return m_recursive && m_recursive->isRunning();
}

quint64 FindToolsController::startDuplicate(const domain::DuplicateQuery &query)
{
    return m_duplicate ? m_duplicate->start(query) : 0;
}

void FindToolsController::cancelDuplicate()
{
    if (m_duplicate) {
        m_duplicate->cancel();
    }
}

bool FindToolsController::isDuplicateRunning() const
{
    return m_duplicate && m_duplicate->isRunning();
}

} // namespace commands
} // namespace miaolan
