#include "commands/ScriptController.h"

#include "commands/CommandRegistry.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"

#include <QFile>
#include <QFileInfo>

#ifdef MIAOLAN_ENABLE_SCRIPTING
#include <QJSEngine>
#include <QJSValue>
#endif

namespace miaolan {
namespace commands {
namespace {

const qint64 kMaxScriptBytes = 1024 * 1024;

bool readScriptContents(const QString &filePath, QString *contents, QString *error)
{
    if (error) {
        error->clear();
    }
    const QString path = filePath.trimmed();
    if (path.isEmpty()) {
        if (error) {
            *error = QStringLiteral("脚本文件路径为空");
        }
        return false;
    }
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        if (error) {
            *error = QStringLiteral("脚本文件不存在：%1").arg(path);
        }
        return false;
    }
    if (info.size() > kMaxScriptBytes) {
        if (error) {
            *error = QStringLiteral("脚本文件过大（上限 1 MB）：%1").arg(path);
        }
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("无法读取脚本文件：%1").arg(path);
        }
        return false;
    }
    const QByteArray data = file.read(kMaxScriptBytes + 1);
    if (data.size() > kMaxScriptBytes) {
        if (error) {
            *error = QStringLiteral("脚本文件过大（上限 1 MB）：%1").arg(path);
        }
        return false;
    }
    if (contents) {
        *contents = QString::fromUtf8(data);
    }
    return true;
}

} // namespace

ScriptApi::ScriptApi(CommandRegistry *registry, WorkspaceController *workspace, QObject *parent)
    : QObject(parent), m_registry(registry), m_workspace(workspace)
{
}

bool ScriptApi::execute(const QString &id)
{
    const QString trimmed = id.trimmed();
    if (!m_registry || trimmed.isEmpty()) {
        return false;
    }
    return m_registry->execute(trimmed);
}

QVariantList ScriptApi::commands() const
{
    QVariantList list;
    if (!m_registry) {
        return list;
    }
    const QStringList ids = m_registry->commandIds();
    list.reserve(ids.size());
    for (const QString &id : ids) {
        list.append(id);
    }
    return list;
}

QVariantMap ScriptApi::activePane() const
{
    if (!m_workspace) {
        return QVariantMap();
    }
    return paneSnapshot(m_workspace->activePane());
}

QVariantMap ScriptApi::pane(int index) const
{
    if (!m_workspace) {
        return QVariantMap();
    }
    return paneSnapshot(index);
}

QVariantMap ScriptApi::paneSnapshot(int index) const
{
    PaneController *pane = m_workspace ? m_workspace->pane(index) : nullptr;
    if (!pane) {
        return QVariantMap();
    }
    QVariantMap map;
    QVariantList selected;
    const QStringList names = pane->selectedNames();
    selected.reserve(names.size());
    for (const QString &name : names) {
        selected.append(name);
    }
    map.insert(QStringLiteral("index"), index);
    map.insert(QStringLiteral("path"), pane->currentTab().path);
    map.insert(QStringLiteral("tabCount"), pane->state().tabs.size());
    map.insert(QStringLiteral("selected"), selected);
    map.insert(QStringLiteral("active"), m_workspace->activePane() == index);
    return map;
}

void ScriptApi::log(const QString &message)
{
    emit logged(message);
}

ScriptController::ScriptController(CommandRegistry *registry, WorkspaceController *workspace,
                                   QObject *parent)
    : QObject(parent), m_registry(registry), m_workspace(workspace)
{
}

bool ScriptController::isCompiledIn()
{
#ifdef MIAOLAN_ENABLE_SCRIPTING
    return true;
#else
    return false;
#endif
}

bool ScriptController::isAvailable() const
{
    return isCompiledIn();
}

void ScriptController::onScriptLog(const QString &message)
{
    emit outputLine(message);
}

QVariant ScriptController::evaluate(const QString &source, const QString &fileName,
                                    QString *error)
{
    if (error) {
        error->clear();
    }
#ifdef MIAOLAN_ENABLE_SCRIPTING
    if (!m_engine) {
        auto *engine = new QJSEngine(this);
        auto *api = new ScriptApi(m_registry, m_workspace, this);
        connect(api, &ScriptApi::logged, this, &ScriptController::onScriptLog);
        engine->globalObject().setProperty(QStringLiteral("miaolan"), engine->newQObject(api));
        m_engine = engine;
    }
    auto *engine = static_cast<QJSEngine *>(m_engine);
    const QJSValue result = engine->evaluate(source, fileName);
    if (result.isError()) {
        if (error) {
            const int line = result.property(QStringLiteral("lineNumber")).toInt();
            const QString message = result.property(QStringLiteral("message")).toString();
            if (line > 0) {
                *error = QStringLiteral("脚本错误（第 %1 行）：%2").arg(line).arg(message);
            } else {
                *error = QStringLiteral("脚本错误：%1").arg(message);
            }
        }
        return QVariant();
    }
    return result.toVariant();
#else
    Q_UNUSED(source);
    Q_UNUSED(fileName);
    if (error) {
        *error = QStringLiteral("当前构建未启用脚本扩展；需使用 -DMIAOLAN_ENABLE_SCRIPTING=ON 重新编译");
    }
    return QVariant();
#endif
}

QVariant ScriptController::runScript(const QString &source, QString *error)
{
    return evaluate(source, QStringLiteral("<script>"), error);
}

QVariant ScriptController::runFile(const QString &filePath, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!isCompiledIn()) {
        if (error) {
            *error = QStringLiteral("当前构建未启用脚本扩展；需使用 -DMIAOLAN_ENABLE_SCRIPTING=ON 重新编译");
        }
        return QVariant();
    }
    QString source;
    if (!readScriptContents(filePath, &source, error)) {
        return QVariant();
    }
    return evaluate(source, filePath, error);
}

QString ScriptController::readScriptFile(const QString &filePath, QString *error)
{
    QString contents;
    if (!readScriptContents(filePath, &contents, error)) {
        return QString();
    }
    return contents;
}

} // namespace commands
} // namespace miaolan
