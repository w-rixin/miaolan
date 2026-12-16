#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

namespace miaolan {
namespace commands {

class CommandRegistry;
class WorkspaceController;

// 脚本扩展（M5 评估）：编译开关 MIAOLAN_ENABLE_SCRIPTING=ON 时通过 QJSEngine 执行
// JavaScript，只向脚本暴露全局对象 miaolan（命令执行 + 面板只读快照 + 日志），
// 不提供文件、网络或进程接口。未启用开关时保留同一套接口并返回明确的中文错误。
class ScriptController : public QObject
{
    Q_OBJECT

public:
    ScriptController(CommandRegistry *registry, WorkspaceController *workspace,
                     QObject *parent = nullptr);

    // 当前二进制是否在编译时开启了脚本扩展。
    static bool isCompiledIn();
    bool isAvailable() const;

    // 执行脚本文本：成功返回最后一个表达式的值（可为无效 QVariant），
    // 失败返回无效 QVariant 并在 error 中给出中文说明。
    QVariant runScript(const QString &source, QString *error = nullptr);
    // 读取脚本文件（UTF-8，上限 1 MB）并执行。
    QVariant runFile(const QString &filePath, QString *error = nullptr);
    // 读取脚本文本供对话框载入编辑器；失败返回空串并填充 error。
    QString readScriptFile(const QString &filePath, QString *error = nullptr);

signals:
    void outputLine(const QString &line);

private slots:
    void onScriptLog(const QString &message);

private:
    QVariant evaluate(const QString &source, const QString &fileName, QString *error);

    CommandRegistry *m_registry = nullptr;
    WorkspaceController *m_workspace = nullptr;
    // 实际类型为 QJSEngine；声明为 QObject* 让头文件不依赖 QtQml，
    // 未启用脚本扩展的构建也保持完全相同的类布局。
    QObject *m_engine = nullptr;
};

// 暴露给脚本的宿主对象：由 ScriptController 创建并绑定为全局 miaolan。
class ScriptApi : public QObject
{
    Q_OBJECT

public:
    ScriptApi(CommandRegistry *registry, WorkspaceController *workspace,
              QObject *parent = nullptr);

public slots:
    // 执行已在命令总线注册的命令；未知命令或空 ID 返回 false。
    bool execute(const QString &id);
    // 命令 ID 列表（按注册顺序）。
    QVariantList commands() const;
    // 当前活动面板 / 指定面板的只读快照（path、tabCount、selected、active 等）。
    QVariantMap activePane() const;
    QVariantMap pane(int index) const;
    void log(const QString &message);

signals:
    void logged(const QString &message);

private:
    QVariantMap paneSnapshot(int index) const;

    CommandRegistry *m_registry = nullptr;
    WorkspaceController *m_workspace = nullptr;
};

} // namespace commands
} // namespace miaolan
