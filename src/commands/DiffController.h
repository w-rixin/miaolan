#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace commands {

// 文件对比命令门面：把 services 的文本读取包装给 UI 层调用（UI 不直接做文件 IO）。
class DiffController : public QObject
{
    Q_OBJECT

public:
    explicit DiffController(QObject *parent = nullptr);

    bool loadLines(const QString &path, QStringList *lines, QString *error) const;
};

} // namespace commands
} // namespace miaolan
