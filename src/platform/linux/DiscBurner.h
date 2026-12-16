#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace platform {

struct OpticalDrive {
    QString device;
    QString model;
};

// 光盘刻录与 ISO 镜像制作：检测光驱/刻录工具，调用 xorriso / genisoimage / mkisofs。
class DiscBurner
{
public:
    static QList<OpticalDrive> drives();
    // 生成 ISO 镜像可用的工具名（xorriso / genisoimage / mkisofs），无则返回空。
    static QString isoBackend();
    // 刻录到光盘可用的工具名（xorriso），无则返回空。
    static QString burnBackend();
    static bool createIso(const QStringList &paths, const QString &isoPath, const QString &label,
                          QString *output, QString *error);
    static bool burnToDisc(const QStringList &paths, const QString &device, const QString &label,
                           QString *output, QString *error);
};

} // namespace platform
} // namespace miaolan
