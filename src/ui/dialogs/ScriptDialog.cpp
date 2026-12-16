#include "ui/dialogs/ScriptDialog.h"

#include "commands/ScriptController.h"

#include <QFileDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {
namespace {

QString describeValue(const QVariant &value)
{
    if (!value.isValid()) {
        return QStringLiteral("undefined");
    }
    switch (value.type()) {
    case QVariant::String:
        return value.toString();
    case QVariant::StringList:
        return value.toStringList().join(QStringLiteral(", "));
    case QVariant::List:
        return QStringLiteral("[数组，%1 项]").arg(value.toList().size());
    case QVariant::Map:
        return QStringLiteral("{对象}");
    case QVariant::Bool:
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    default:
        return value.toString();
    }
}

} // namespace

ScriptDialog::ScriptDialog(commands::ScriptController *controller, QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("运行脚本"));
    resize(720, 560);

    auto *layout = new QVBoxLayout(this);
    auto *hint = new QLabel(
        tr("脚本以 JavaScript 执行，可用全局对象 miaolan："
           "miaolan.execute(\"命令ID\") 执行命令，miaolan.commands() 列出可用命令，"
           "miaolan.activePane()/miaolan.pane(i) 读取面板快照，miaolan.log(\"文本\") 输出日志。"
           "脚本只能触发已注册命令，没有文件、网络或进程访问接口，也不会自动运行。"),
        this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *toolRow = new QHBoxLayout();
    auto *openButton = new QPushButton(tr("打开脚本文件…"), this);
    toolRow->addWidget(openButton);
    m_runButton = new QPushButton(tr("运行"), this);
    m_runButton->setDefault(true);
    toolRow->addWidget(m_runButton);
    auto *clearButton = new QPushButton(tr("清空输出"), this);
    toolRow->addWidget(clearButton);
    toolRow->addStretch(1);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    toolRow->addWidget(closeButton);
    layout->addLayout(toolRow);

    m_editor = new QPlainTextEdit(this);
    m_editor->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_editor->setPlaceholderText(
        tr("在此输入脚本，例如：\n"
           "miaolan.log(\"当前目录：\" + miaolan.activePane().path);\n"
           "miaolan.execute(\"nav.up\");"));
    layout->addWidget(m_editor, 1);

    layout->addWidget(new QLabel(tr("输出："), this));
    m_output = new QListWidget(this);
    layout->addWidget(m_output);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    connect(openButton, &QPushButton::clicked, this, &ScriptDialog::onOpenFile);
    connect(m_runButton, &QPushButton::clicked, this, &ScriptDialog::onRun);
    connect(clearButton, &QPushButton::clicked, this, &ScriptDialog::onClearOutput);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);

    const bool available = m_controller && m_controller->isAvailable();
    m_runButton->setEnabled(available);
    openButton->setEnabled(available);
    m_editor->setReadOnly(!available);
    if (!available) {
        m_status->setText(
            tr("当前构建未启用脚本扩展；需使用 -DMIAOLAN_ENABLE_SCRIPTING=ON 重新编译。"));
        return;
    }
    connect(m_controller, &commands::ScriptController::outputLine, this, &ScriptDialog::onOutput);
    m_status->setText(tr("就绪。"));
}

void ScriptDialog::appendOutput(const QString &line)
{
    m_output->addItem(line);
    m_output->scrollToBottom();
}

void ScriptDialog::onOutput(const QString &line)
{
    appendOutput(tr("[日志] %1").arg(line));
}

void ScriptDialog::onClearOutput()
{
    m_output->clear();
}

void ScriptDialog::onOpenFile()
{
    if (!m_controller) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开脚本文件"), QString(), tr("JavaScript 脚本 (*.js);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    const QString source = m_controller->readScriptFile(path, &error);
    if (!error.isEmpty()) {
        m_status->setText(tr("读取失败：%1").arg(error));
        return;
    }
    m_editor->setPlainText(source);
    m_status->setText(tr("已载入：%1").arg(path));
}

void ScriptDialog::onRun()
{
    if (!m_controller) {
        return;
    }
    appendOutput(tr("—— 开始执行 ——"));
    QString error;
    const QVariant result = m_controller->runScript(m_editor->toPlainText(), &error);
    if (!error.isEmpty()) {
        appendOutput(tr("运行失败：%1").arg(error));
        m_status->setText(tr("运行失败。"));
        return;
    }
    appendOutput(tr("返回值：%1").arg(describeValue(result)));
    m_status->setText(tr("执行完成。"));
}

} // namespace ui
} // namespace miaolan
