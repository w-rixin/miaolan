#pragma once

#include "domain/FileMetadata.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {
class MetadataStore;
}

namespace commands {

// 元数据命令层控制器：内存缓存（按绝对路径）+ 持久化转发，UI 只依赖本控制器。
// 写入时统一规范化（标签去空白/去重、星级夹到 0–5、颜色仅接受预设键），
// 字段全空则删除记录；每次变更发 metadataChanged 供列表刷新着色。
class MetadataController : public QObject
{
    Q_OBJECT

public:
    explicit MetadataController(services::MetadataStore *store, QObject *parent = nullptr);

    bool load(QString *error = nullptr);
    domain::FileMetadata metadataFor(const QString &absPath) const;
    const QHash<QString, domain::FileMetadata> &allMetadata() const { return m_cache; }
    int annotatedCount() const { return m_cache.size(); }

    bool setMetadata(const domain::FileMetadata &item, QString *error = nullptr);
    bool clearMetadata(const QString &absPath, QString *error = nullptr);

    static QStringList colorKeys();
    static bool isValidColor(const QString &key);
    static QStringList iconKeys();
    static bool isValidIcon(const QString &key);

signals:
    void metadataChanged(const QString &absPath);
    void cacheReloaded();

private:
    services::MetadataStore *m_store = nullptr;
    QHash<QString, domain::FileMetadata> m_cache;
};

} // namespace commands
} // namespace miaolan
