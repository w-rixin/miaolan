#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 文件元数据（按绝对路径关联）：标签、0–5 星级、预设颜色与文字描述。
// 全部字段为空/零视为「无标注」，保存时会删除对应记录。
struct FileMetadata {
    QString absPath;
    QStringList tags;
    int rating = 0; // 0–5，0 表示未评分
    QString color;  // 预设颜色键（red/orange/yellow/green/blue/purple）或空
    QString description;
    QString icon; // 文件夹自定义图标（主题图标名）或空

    bool isEmpty() const
    {
        return tags.isEmpty() && rating <= 0 && color.isEmpty() && description.isEmpty()
               && icon.isEmpty();
    }
};

} // namespace domain
} // namespace miaolan

Q_DECLARE_METATYPE(miaolan::domain::FileMetadata)
