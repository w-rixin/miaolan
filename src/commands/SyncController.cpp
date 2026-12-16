#include "commands/SyncController.h"

#include "domain/SyncPlan.h"
#include "infra/PathUtils.h"
#include "services/operations/OperationEngine.h"
#include "services/sync/DirectoryComparer.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

namespace miaolan {
namespace commands {
namespace {

constexpr qint64 kMaxPlanBytes = 4 * 1024 * 1024;

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool isSameOrUnder(const QString &candidate, const QString &dir)
{
    if (candidate == dir) {
        return true;
    }
    if (dir == QStringLiteral("/")) {
        return candidate.startsWith(QLatin1Char('/'));
    }
    return candidate.startsWith(dir + QLatin1Char('/'));
}

QString resolvedPath(const QString &raw)
{
    const QString cleaned = path::clean(raw);
    if (cleaned.isEmpty()) {
        return QString();
    }
    const QFileInfo info(cleaned);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? cleaned : canonical;
}

} // namespace

SyncController::SyncController(services::OperationEngine *engine, QObject *parent)
    : QObject(parent), m_engine(engine)
{
}

bool SyncController::validateRoots(const QString &leftRoot, const QString &rightRoot,
                                   QString *error) const
{
    if (leftRoot.isEmpty() || rightRoot.isEmpty()) {
        return fail(error, QStringLiteral("左右目录不能为空"));
    }
    const QFileInfo leftInfo(leftRoot);
    if (!leftInfo.exists()) {
        return fail(error, QStringLiteral("左目录不存在：%1").arg(leftRoot));
    }
    if (!leftInfo.isDir()) {
        return fail(error, QStringLiteral("左路径不是文件夹：%1").arg(leftRoot));
    }
    const QFileInfo rightInfo(rightRoot);
    if (!rightInfo.exists()) {
        return fail(error, QStringLiteral("右目录不存在：%1").arg(rightRoot));
    }
    if (!rightInfo.isDir()) {
        return fail(error, QStringLiteral("右路径不是文件夹：%1").arg(rightRoot));
    }
    const QString left = resolvedPath(leftRoot);
    const QString right = resolvedPath(rightRoot);
    if (isSameOrUnder(left, right) || isSameOrUnder(right, left)) {
        return fail(error, QStringLiteral("左右目录不能相同或相互包含"));
    }
    return true;
}

bool SyncController::compare(const QString &leftRoot, const QString &rightRoot,
                             const domain::SyncOptions &options, QString *error)
{
    if (error) {
        error->clear();
    }
    const QString left = path::clean(leftRoot);
    const QString right = path::clean(rightRoot);
    if (!validateRoots(left, right, error)) {
        return false;
    }
    QList<domain::SyncEntry> entries;
    if (!services::DirectoryComparer::compare(left, right, options, &entries, error)) {
        return false;
    }
    domain::applyDefaultSyncActions(entries);
    m_leftRoot = left;
    m_rightRoot = right;
    m_options = options;
    m_entries = entries;
    m_hasResult = true;
    emit compareChanged();
    return true;
}

void SyncController::clear()
{
    m_leftRoot.clear();
    m_rightRoot.clear();
    m_entries.clear();
    m_hasResult = false;
    emit compareChanged();
}

int SyncController::indexOf(const QString &relativePath) const
{
    for (int index = 0; index < m_entries.size(); ++index) {
        if (m_entries.at(index).relativePath == relativePath) {
            return index;
        }
    }
    return -1;
}

bool SyncController::setAction(const QString &relativePath, domain::SyncAction action,
                               QString *error)
{
    if (error) {
        error->clear();
    }
    if (!domain::isValidSyncAction(action)) {
        return fail(error, QStringLiteral("未知的同步动作"));
    }
    const int index = indexOf(relativePath);
    if (index < 0) {
        return fail(error, QStringLiteral("比较结果中没有该项目：%1").arg(relativePath));
    }
    domain::SyncEntry &entry = m_entries[index];
    if (!domain::isSyncActionAllowed(entry, action)) {
        return fail(error, QStringLiteral("动作「%1」不适用于「%2」")
                               .arg(domain::syncActionTitle(action),
                                    domain::syncDiffTitle(entry.diff)));
    }
    if (entry.action == action) {
        return true;
    }
    entry.action = action;
    emit actionsChanged();
    return true;
}

void SyncController::applyDefaultActions()
{
    domain::applyDefaultSyncActions(m_entries);
    emit actionsChanged();
}

void SyncController::clearActions()
{
    for (domain::SyncEntry &entry : m_entries) {
        entry.action = domain::SyncAction::None;
    }
    emit actionsChanged();
}

int SyncController::actionableCount() const
{
    int count = 0;
    for (const domain::SyncEntry &entry : m_entries) {
        if (entry.action != domain::SyncAction::None) {
            ++count;
        }
    }
    return count;
}

QString SyncController::parentRelative(const QString &relativePath)
{
    const int slash = relativePath.lastIndexOf(QLatin1Char('/'));
    return slash > 0 ? relativePath.left(slash) : QString();
}

int SyncController::execute(QString *error)
{
    if (error) {
        error->clear();
    }
    if (!m_engine) {
        fail(error, QStringLiteral("文件操作引擎不可用"));
        return -1;
    }
    if (!m_hasResult) {
        fail(error, QStringLiteral("请先比较左右目录"));
        return -1;
    }
    QHash<QString, int> indexByPath;
    for (int index = 0; index < m_entries.size(); ++index) {
        indexByPath.insert(m_entries.at(index).relativePath, index);
    }

    int queued = 0;
    for (int index = 0; index < m_entries.size(); ++index) {
        const domain::SyncEntry &entry = m_entries.at(index);
        if (entry.action == domain::SyncAction::None) {
            continue;
        }
        // 祖先目录已按同方向复制时，子项随目录一起复制，不再单独入队。
        bool covered = false;
        QString ancestor = parentRelative(entry.relativePath);
        while (!ancestor.isEmpty()) {
            const auto found = indexByPath.constFind(ancestor);
            if (found != indexByPath.constEnd()) {
                const domain::SyncEntry &upper = m_entries.at(found.value());
                if (upper.action == entry.action) {
                    if (entry.action == domain::SyncAction::CopyToRight && upper.leftIsDir) {
                        covered = true;
                        break;
                    }
                    if (entry.action == domain::SyncAction::CopyToLeft && upper.rightIsDir) {
                        covered = true;
                        break;
                    }
                }
            }
            ancestor = parentRelative(ancestor);
        }
        if (covered) {
            continue;
        }

        const QString parent = parentRelative(entry.relativePath);
        if (entry.action == domain::SyncAction::CopyToRight) {
            const QString source = path::child(m_leftRoot, entry.relativePath);
            const QString destDir =
                parent.isEmpty() ? m_rightRoot : path::child(m_rightRoot, parent);
            m_engine->copy(QStringList{source}, destDir, domain::ConflictChoice::Overwrite);
            ++queued;
        } else {
            const QString source = path::child(m_rightRoot, entry.relativePath);
            const QString destDir =
                parent.isEmpty() ? m_leftRoot : path::child(m_leftRoot, parent);
            m_engine->copy(QStringList{source}, destDir, domain::ConflictChoice::Overwrite);
            ++queued;
        }
    }

    if (queued == 0) {
        fail(error, QStringLiteral("没有勾选任何同步操作"));
        return -1;
    }
    return queued;
}

bool SyncController::exportPlan(const QString &filePath, QString *error) const
{
    if (error) {
        error->clear();
    }
    if (filePath.isEmpty()) {
        return fail(error, QStringLiteral("计划文件路径为空"));
    }
    if (!m_hasResult) {
        return fail(error, QStringLiteral("请先比较左右目录"));
    }
    domain::SyncPlan plan;
    plan.leftRoot = m_leftRoot;
    plan.rightRoot = m_rightRoot;
    plan.options = m_options;
    for (const domain::SyncEntry &entry : m_entries) {
        if (entry.action != domain::SyncAction::None) {
            plan.actions.insert(entry.relativePath, entry.action);
        }
    }
    if (plan.actions.isEmpty()) {
        return fail(error, QStringLiteral("当前没有可保存的同步操作"));
    }
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return fail(error, QStringLiteral("无法写入计划文件：%1").arg(file.errorString()));
    }
    const QJsonObject root = domain::syncPlanToJson(plan);
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        return fail(error, QStringLiteral("保存计划失败：%1").arg(file.errorString()));
    }
    return true;
}

bool SyncController::importPlan(const QString &filePath, QString *error)
{
    if (error) {
        error->clear();
    }
    if (filePath.isEmpty()) {
        return fail(error, QStringLiteral("计划文件路径为空"));
    }
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return fail(error, QStringLiteral("无法读取计划文件：%1").arg(file.errorString()));
    }
    if (file.size() > kMaxPlanBytes) {
        return fail(error, QStringLiteral("计划文件过大"));
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return fail(error, QStringLiteral("计划文件不是有效的 JSON 对象"));
    }
    domain::SyncPlan plan;
    if (!domain::syncPlanFromJson(document.object(), &plan, error)) {
        return false;
    }
    if (!compare(plan.leftRoot, plan.rightRoot, plan.options, error)) {
        return false;
    }
    bool changed = false;
    for (auto it = plan.actions.constBegin(); it != plan.actions.constEnd(); ++it) {
        const int index = indexOf(it.key());
        if (index < 0) {
            continue;
        }
        domain::SyncEntry &entry = m_entries[index];
        if (!domain::isSyncActionAllowed(entry, it.value())) {
            continue;
        }
        if (entry.action != it.value()) {
            entry.action = it.value();
            changed = true;
        }
    }
    if (changed) {
        emit actionsChanged();
    }
    return true;
}

} // namespace commands
} // namespace miaolan
