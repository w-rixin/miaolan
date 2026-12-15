#include "domain/Rename.h"

namespace miaolan {
namespace domain {

bool RenamePlan::hasErrors() const
{
    if (!ruleError.isEmpty()) {
        return true;
    }
    for (const RenameItem &item : items) {
        if (!item.error.isEmpty()) {
            return true;
        }
    }
    return false;
}

int RenamePlan::changedCount() const
{
    int count = 0;
    for (const RenameItem &item : items) {
        if (item.changed && item.error.isEmpty()) {
            ++count;
        }
    }
    return count;
}

bool RenamePlan::executable() const
{
    return !hasErrors() && changedCount() > 0;
}

} // namespace domain
} // namespace miaolan
