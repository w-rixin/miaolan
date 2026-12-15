#pragma once

#include <QString>
#include <QtGlobal>

namespace miaolan {
namespace infra {

// 人类可读的文件大小，例如 "0 B"、"512 B"、"1.5 KB"、"2.0 MB"。
QString formatByteSize(qint64 bytes);

// 修改时间显示（本地时区 "yyyy-MM-dd HH:mm"）；非法时间返回空串。
QString formatModifiedTime(qint64 epochSecs);

} // namespace infra
} // namespace miaolan
