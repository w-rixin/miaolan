#pragma once

#include <QList>
#include <QString>

namespace miaolan {
namespace platform {

struct DesktopApp {
    QString name;
    QString exec;
    QString icon;
    QString desktopId; // .desktop 文件名（不含扩展名），用于 MIME 关联匹配
    QString note;      // 「系统默认」/「系统推荐」
};

// 桌面集成：默认程序打开文件、枚举 .desktop 应用、按指定应用打开。
class DesktopLauncher
{
public:
    static bool openDefault(const QString &path, QString *error);
    static QList<DesktopApp> applications();
    // 按系统 MIME 关联排序：系统默认应用 → 关联应用 → 其余应用（按名称）。
    static QList<DesktopApp> applicationsFor(const QString &path);
    // 系统默认应用的 desktopId（读取 mimeapps.list / defaults.list），无则返回空。
    static QString defaultAppId(const QString &path);
    static bool launch(const DesktopApp &app, const QString &path, QString *error);
};

} // namespace platform
} // namespace miaolan
