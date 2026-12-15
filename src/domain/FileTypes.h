#pragma once

#include "domain/FileEntry.h"

#include <QString>

namespace miaolan {
namespace domain {

enum class FileKind { Folder = 0, Document, Image, Video, Audio, Archive, Other };

// 按扩展名归类（文件夹单独一类）。
FileKind kindOf(const FileEntry &entry);

// 分组用的类别名（中文，用户可见）。
QString kindTitle(FileKind kind);

// 固定分组顺序：文件夹 → 文档 → 图片 → 视频 → 音频 → 压缩包 → 其他。
int kindRank(FileKind kind);

// 类型列显示文本，例如「文件夹」「PNG 图片」「ZIP 压缩包」。
QString typeDescription(const FileEntry &entry);

} // namespace domain
} // namespace miaolan
