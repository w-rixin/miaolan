#include "domain/NavigationHistory.h"

namespace miaolan {
namespace domain {
namespace {

void trimOldest(QStringList &stack)
{
    while (stack.size() > NavigationHistory::kMaxDepth) {
        stack.removeFirst();
    }
}

} // namespace

bool NavigationHistory::record(TabState &tab, const QString &targetPath)
{
    if (targetPath.isEmpty() || targetPath == tab.path) {
        return false;
    }
    if (!tab.path.isEmpty()) {
        tab.backStack.append(tab.path);
        trimOldest(tab.backStack);
    }
    tab.forwardStack.clear();
    tab.path = targetPath;
    return true;
}

bool NavigationHistory::canGoBack(const TabState &tab)
{
    return !tab.backStack.isEmpty();
}

bool NavigationHistory::canGoForward(const TabState &tab)
{
    return !tab.forwardStack.isEmpty();
}

bool NavigationHistory::goBack(TabState &tab)
{
    if (tab.backStack.isEmpty()) {
        return false;
    }
    if (!tab.path.isEmpty()) {
        tab.forwardStack.append(tab.path);
        trimOldest(tab.forwardStack);
    }
    tab.path = tab.backStack.takeLast();
    return true;
}

bool NavigationHistory::goForward(TabState &tab)
{
    if (tab.forwardStack.isEmpty()) {
        return false;
    }
    if (!tab.path.isEmpty()) {
        tab.backStack.append(tab.path);
        trimOldest(tab.backStack);
    }
    tab.path = tab.forwardStack.takeLast();
    return true;
}

bool NavigationHistory::goUp(TabState &tab)
{
    const QString parent = parentPath(tab.path);
    if (parent.isEmpty() || parent == tab.path) {
        return false;
    }
    return record(tab, parent);
}

QString NavigationHistory::parentPath(const QString &path)
{
    QString trimmed = path;
    while (trimmed.size() > 1 && trimmed.endsWith(QLatin1Char('/'))) {
        trimmed.chop(1);
    }
    if (trimmed.isEmpty() || trimmed == QStringLiteral("/")) {
        return QString();
    }
    const int slash = trimmed.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return QStringLiteral("/");
    }
    return trimmed.left(slash);
}

} // namespace domain
} // namespace miaolan
