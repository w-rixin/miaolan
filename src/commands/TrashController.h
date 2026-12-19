#pragma once

#include "domain/TrashEntry.h"

#include <QObject>
#include <QVector>

namespace miaolan {
namespace commands {

// 回收站命令门面：把 platform 存储层与 UI 解耦，UI 不直接做文件 IO 或依赖 platform。
class TrashController : public QObject
{
    Q_OBJECT

public:
    explicit TrashController(QObject *parent = nullptr);

    QVector<domain::TrashEntry> list() const;
    bool restore(const QString &infoPath, QString *error);
    bool permanentDelete(const QString &infoPath, QString *error);
    int empty(QString *error);
};

} // namespace commands
} // namespace miaolan
