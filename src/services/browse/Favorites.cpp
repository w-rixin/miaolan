#include "services/browse/Favorites.h"

#include "infra/PathUtils.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>

namespace miaolan {
namespace services {
namespace {

constexpr int kSchemaVersion = 1;

} // namespace

Favorites::Favorites(const QString &filePath)
    : m_filePath(filePath)
{
}

bool Favorites::load(QString *error)
{
    m_items.clear();
    QFile file(m_filePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("无法读取收藏：%1").arg(file.errorString());
        }
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        qWarning().noquote() << QStringLiteral("收藏文件损坏，已忽略：%1").arg(m_filePath);
        return true;
    }

    const QJsonArray items = document.object().value(QStringLiteral("items")).toArray();
    for (const QJsonValue &value : items) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        const QString cleanedPath =
            path::clean(object.value(QStringLiteral("path")).toString());
        if (cleanedPath.isEmpty() || contains(cleanedPath)) {
            continue;
        }
        FavoriteItem item;
        item.path = cleanedPath;
        item.name = object.value(QStringLiteral("name")).toString();
        if (item.name.isEmpty()) {
            item.name = path::displayName(cleanedPath);
        }
        m_items.append(item);
    }
    return true;
}

bool Favorites::save(QString *error) const
{
    const QFileInfo info(m_filePath);
    if (!info.absolutePath().isEmpty() && !QDir().mkpath(info.absolutePath())) {
        if (error) {
            *error = QStringLiteral("无法创建配置目录：%1").arg(info.absolutePath());
        }
        return false;
    }

    QJsonArray items;
    for (const FavoriteItem &item : m_items) {
        QJsonObject object;
        object.insert(QStringLiteral("name"), item.name);
        object.insert(QStringLiteral("path"), item.path);
        items.append(object);
    }
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    root.insert(QStringLiteral("items"), items);

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QStringLiteral("无法写入收藏：%1").arg(file.errorString());
        }
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error) {
            *error = QStringLiteral("保存收藏失败：%1").arg(file.errorString());
        }
        return false;
    }
    return true;
}

bool Favorites::contains(const QString &rawPath) const
{
    const QString cleaned = path::clean(rawPath);
    for (const FavoriteItem &item : m_items) {
        if (item.path == cleaned) {
            return true;
        }
    }
    return false;
}

bool Favorites::add(const QString &rawPath)
{
    const QString cleaned = path::clean(rawPath);
    if (cleaned.isEmpty() || contains(cleaned)) {
        return false;
    }
    FavoriteItem item;
    item.path = cleaned;
    item.name = path::displayName(cleaned);
    if (item.name.isEmpty()) {
        item.name = cleaned;
    }
    m_items.append(item);
    return true;
}

bool Favorites::remove(const QString &rawPath)
{
    const QString cleaned = path::clean(rawPath);
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).path == cleaned) {
            m_items.removeAt(i);
            return true;
        }
    }
    return false;
}

} // namespace services
} // namespace miaolan
