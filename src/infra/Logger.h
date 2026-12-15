#pragma once

namespace miaolan {
namespace logging {

// 安装日志处理器：写 stderr + ~/.cache/miaolan/logs/miaolan.log。进程生命周期内调用一次。
void install();

} // namespace logging
} // namespace miaolan
