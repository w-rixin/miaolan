#pragma once

#include <QList>
#include <QString>

namespace miaolan {
namespace platform {

struct DesktopApp {
    QString name;
    QString exec;
    QString icon;
};

// 桌面集成：默认程序打开文件、枚举 .desktop 应用、按指定应用打开。
class DesktopLauncher
{
public:
    static bool openDefault(const QString &path, QString *error);
    static QList<DesktopApp> applications();
    static bool launch(const DesktopApp &app, const QString &path, QString *error);
};

} // namespace platform
} // namespace miaolan
