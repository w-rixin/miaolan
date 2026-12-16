#include "commands/MetadataController.h"

#include "services/metadata/MetadataStore.h"

namespace miaolan {
namespace commands {

MetadataController::MetadataController(services::MetadataStore *store, QObject *parent)
    : QObject(parent), m_store(store)
{
}

bool MetadataController::load(QString *error)
{
    m_cache.clear();
    if (!m_store || !m_store->isOpen()) {
        emit cacheReloaded();
        return true;
    }
    QVector<domain::FileMetadata> items;
    if (!m_store->loadAll(&items, error)) {
        emit cacheReloaded();
        return false;
    }
    for (const domain::FileMetadata &item : items) {
        if (!item.absPath.isEmpty()) {
            m_cache.insert(item.absPath, item);
        }
    }
    emit cacheReloaded();
    return true;
}

domain::FileMetadata MetadataController::metadataFor(const QString &absPath) const
{
    return m_cache.value(absPath);
}

QStringList MetadataController::colorKeys()
{
    return {QStringLiteral("red"), QStringLiteral("orange"), QStringLiteral("yellow"),
            QStringLiteral("green"), QStringLiteral("blue"), QStringLiteral("purple")};
}

bool MetadataController::isValidColor(const QString &key)
{
    return key.isEmpty() || colorKeys().contains(key);
}

QStringList MetadataController::iconKeys()
{
    return {QStringLiteral("folder-documents"), QStringLiteral("folder-download"),
            QStringLiteral("folder-pictures"), QStringLiteral("folder-music"),
            QStringLiteral("folder-videos"), QStringLiteral("folder-favorites"),
            QStringLiteral("folder-important"), QStringLiteral("folder-publicshare"),
            QStringLiteral("folder-templates"), QStringLiteral("folder-red"),
            QStringLiteral("folder-green"), QStringLiteral("folder-blue")};
}

bool MetadataController::isValidIcon(const QString &key)
{
    return key.isEmpty() || iconKeys().contains(key);
}

bool MetadataController::setMetadata(const domain::FileMetadata &item, QString *error)
{
    domain::FileMetadata cleaned;
    cleaned.absPath = item.absPath.trimmed();
    if (cleaned.absPath.isEmpty()) {
        if (error) {
            *error = QStringLiteral("文件路径为空");
        }
        return false;
    }
    for (const QString &rawTag : item.tags) {
        const QString tag = rawTag.trimmed();
        if (!tag.isEmpty() && !cleaned.tags.contains(tag)) {
            cleaned.tags.append(tag);
        }
    }
    cleaned.rating = qBound(0, item.rating, 5);
    cleaned.color = isValidColor(item.color.trimmed()) ? item.color.trimmed() : QString();
    cleaned.description = item.description.trimmed();
    cleaned.icon = isValidIcon(item.icon.trimmed()) ? item.icon.trimmed() : QString();

    if (!cleaned.isEmpty() && (!m_store || !m_store->isOpen())) {
        if (error) {
            *error = QStringLiteral("元数据库不可用");
        }
        return false;
    }
    if (cleaned.isEmpty()) {
        return clearMetadata(cleaned.absPath, error);
    }
    if (!m_store->save(cleaned, error)) {
        return false;
    }
    m_cache.insert(cleaned.absPath, cleaned);
    emit metadataChanged(cleaned.absPath);
    return true;
}

bool MetadataController::clearMetadata(const QString &absPath, QString *error)
{
    const QString path = absPath.trimmed();
    if (path.isEmpty()) {
        return false;
    }
    if (m_store && m_store->isOpen() && m_cache.contains(path)) {
        if (!m_store->remove(path, error)) {
            return false;
        }
    }
    if (m_cache.remove(path) > 0) {
        emit metadataChanged(path);
    }
    return true;
}

} // namespace commands
} // namespace miaolan
