#pragma once

#include <QList>
#include <QString>

namespace miaolan {
namespace services {

struct FavoriteItem {
    QString name;
    QString path;
};

// 收藏夹：~/.config/miaolan/favorites.json（原子写入）。
class Favorites
{
public:
    explicit Favorites(const QString &filePath);

    bool load(QString *error = nullptr);
    bool save(QString *error = nullptr) const;

    QList<FavoriteItem> items() const { return m_items; }
    bool contains(const QString &path) const;
    bool add(const QString &path);
    bool remove(const QString &path);

    QString filePath() const { return m_filePath; }

private:
    QString m_filePath;
    QList<FavoriteItem> m_items;
};

} // namespace services
} // namespace miaolan
