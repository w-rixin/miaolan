#pragma once

#include <QObject>
#include <QStringList>

namespace miaolan {
namespace commands {

// 调用廉勤通「通过廉勤通发送」：复用其 --send-to 参数协议，
// 秒览只负责把当前选中的本地路径交给廉勤通，不做传输本身。
class LanchatSendController : public QObject
{
    Q_OBJECT

public:
    explicit LanchatSendController(QObject *parent = nullptr);

    // 解析廉勤通可执行文件：优先用其生成的 desktop 入口（可能是自定义安装路径），
    // 再回退常见安装路径与 PATH。
    static QString executablePath();

    // 把路径交给廉勤通；至少需要一个本地绝对路径。
    bool sendPaths(const QStringList &paths, QString *error = nullptr) const;
};

} // namespace commands
} // namespace miaolan
