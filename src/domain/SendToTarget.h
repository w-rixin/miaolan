#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace domain {

// 「发送到」目标：一键把选中项交给外部程序处理（命令 + 参数模板）。
struct SendToTarget {
    static constexpr int kMaxNameLength = 64;
    static constexpr int kMaxCommandLength = 1024;
    static constexpr int kMaxArgumentLength = 4096;
    static constexpr int kMaxArguments = 32;

    QString id;        // 唯一标识（字母/数字/-/_，≤64）
    QString name;      // 菜单显示名
    QString command;   // 可执行文件绝对/相对路径，或 PATH 中的命令名
    QStringList arguments; // 参数模板（含 %f %d %n %% 占位符）

    bool isValid() const;
    bool operator==(const SendToTarget &other) const;
    bool operator!=(const SendToTarget &other) const { return !(*this == other); }

    QJsonObject toJson() const;
    // 任一字段非法或缺失时返回空目标（isValid() 为 false）。
    static SendToTarget fromJson(const QJsonObject &object);
};

// 规范化函数：非法输入返回空串。
QString normalizeSendToId(const QString &raw);
QString normalizeSendToName(const QString &raw);
bool isValidSendToCommand(const QString &raw);
bool isValidSendToArgument(const QString &raw);

// 展开参数模板：
//   %f  选中的路径：独立参数 "%f" 展开为多个参数；内嵌 "--file=%f" 对每个路径各生成一个参数
//   %d  当前目录（workingDir）
//   %n  首个选中项的文件名
//   %%  字面百分号
// 模板中未出现 %f 时，自动把全部 paths 追加到参数末尾。
// paths 为空且模板含 %f 时，%f 展开为空串。
QStringList expandSendToArguments(const QStringList &templates, const QStringList &paths,
                                  const QString &directory);

} // namespace domain
} // namespace miaolan
