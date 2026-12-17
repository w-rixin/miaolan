#include "commands/FileActions.h"

#include "services/operations/OperationEngine.h"

namespace miaolan {
namespace commands {

QList<domain::OperationRecord> FileActions::operationHistory() const
{
    return m_engine ? m_engine->history() : QList<domain::OperationRecord>();
}

quint64 FileActions::retryOperation(int index)
{
    return m_engine ? m_engine->retry(index) : 0;
}

void FileActions::clearOperationHistory()
{
    if (m_engine) {
        m_engine->clearHistory();
    }
}

} // namespace commands
} // namespace miaolan
