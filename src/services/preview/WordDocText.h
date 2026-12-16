#pragma once

#include <QByteArray>
#include <QString>

namespace miaolan {
namespace services {

// 内置提取 Word 97-2003（.doc）正文文本，不依赖外部 antiword。
bool extractLegacyDocText(const QByteArray &fileData, QString *text, QString *error);

} // namespace services
} // namespace miaolan
