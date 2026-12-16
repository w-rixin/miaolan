#include "ui/dialogs/FileTypeSettingsDialog.h"

#include "commands/FileTypeController.h"
#include "domain/FileTypeRule.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

FileTypeSettingsDialog::FileTypeSettingsDialog(commands::FileTypeController *controller,
                                               QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("文件类型"));
    resize(720, 540);

    auto *layout = new QVBoxLayout(this);
    auto *hint = new QLabel(
        tr("自定义扩展名的分类、图标、行颜色与打开方式（保存在用户配置中，不改动系统 MIME 数据库）。"
           "扩展名不含点号；图标填主题图标名（留空沿用类别默认图标）；行颜色用 #RGB 或 #RRGGBB；"
           "打开命令留空使用系统默认程序，填写后打开该类型文件时按参数模板启动"
           "（%f 文件路径、%d 所在目录、%n 文件名、%% 百分号）。"),
        this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *body = new QHBoxLayout();
    auto *left = new QVBoxLayout();
    m_list = new QListWidget(this);
    m_list->setMinimumWidth(200);
    left->addWidget(m_list, 1);
    auto *listButtons = new QHBoxLayout();
    auto *newButton = new QPushButton(tr("新增"), this);
    listButtons->addWidget(newButton);
    m_deleteButton = new QPushButton(tr("删除"), this);
    listButtons->addWidget(m_deleteButton);
    listButtons->addStretch(1);
    left->addLayout(listButtons);
    body->addLayout(left, 1);

    auto *right = new QVBoxLayout();
    auto *form = new QFormLayout();
    m_suffixEdit = new QLineEdit(this);
    m_suffixEdit->setPlaceholderText(tr("例如 log、xyz（不含点号）"));
    form->addRow(tr("扩展名："), m_suffixEdit);
    m_kindCombo = new QComboBox(this);
    m_kindCombo->addItem(tr("文档"), static_cast<int>(domain::FileKind::Document));
    m_kindCombo->addItem(tr("图片"), static_cast<int>(domain::FileKind::Image));
    m_kindCombo->addItem(tr("视频"), static_cast<int>(domain::FileKind::Video));
    m_kindCombo->addItem(tr("音频"), static_cast<int>(domain::FileKind::Audio));
    m_kindCombo->addItem(tr("压缩包"), static_cast<int>(domain::FileKind::Archive));
    m_kindCombo->addItem(tr("其他"), static_cast<int>(domain::FileKind::Other));
    form->addRow(tr("类别："), m_kindCombo);
    m_iconEdit = new QLineEdit(this);
    m_iconEdit->setPlaceholderText(tr("主题图标名，如 text-x-generic（可留空）"));
    form->addRow(tr("图标："), m_iconEdit);
    auto *colorRow = new QHBoxLayout();
    m_colorEdit = new QLineEdit(this);
    m_colorEdit->setPlaceholderText(QStringLiteral("#RRGGBB"));
    colorRow->addWidget(m_colorEdit, 1);
    auto *pickColorButton = new QPushButton(tr("选择…"), this);
    colorRow->addWidget(pickColorButton);
    form->addRow(tr("行颜色："), colorRow);
    auto *commandRow = new QHBoxLayout();
    m_commandEdit = new QLineEdit(this);
    m_commandEdit->setPlaceholderText(tr("留空使用系统默认程序；或绝对路径 / PATH 命令名"));
    commandRow->addWidget(m_commandEdit, 1);
    auto *browseButton = new QPushButton(tr("浏览…"), this);
    commandRow->addWidget(browseButton);
    form->addRow(tr("打开命令："), commandRow);
    right->addLayout(form);
    right->addWidget(new QLabel(tr("参数模板（每行一个，命令留空时无需填写）："), this));
    m_argsEdit = new QPlainTextEdit(this);
    m_argsEdit->setPlaceholderText(QStringLiteral("%f"));
    right->addWidget(m_argsEdit, 1);
    body->addLayout(right, 2);
    layout->addLayout(body, 1);

    auto *footer = new QHBoxLayout();
    m_modeLabel = new QLabel(this);
    footer->addWidget(m_modeLabel);
    footer->addStretch(1);
    auto *clearButton = new QPushButton(tr("清空全部规则"), this);
    footer->addWidget(clearButton);
    m_saveButton = new QPushButton(tr("保存"), this);
    m_saveButton->setDefault(true);
    footer->addWidget(m_saveButton);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    footer->addWidget(closeButton);
    layout->addLayout(footer);

    connect(m_list, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *, QListWidgetItem *) { onSelectionChanged(); });
    connect(newButton, &QPushButton::clicked, this, &FileTypeSettingsDialog::onNew);
    connect(browseButton, &QPushButton::clicked, this, &FileTypeSettingsDialog::onBrowseCommand);
    connect(pickColorButton, &QPushButton::clicked, this, &FileTypeSettingsDialog::onPickColor);
    connect(m_saveButton, &QPushButton::clicked, this, &FileTypeSettingsDialog::onSave);
    connect(m_deleteButton, &QPushButton::clicked, this, &FileTypeSettingsDialog::onDelete);
    connect(clearButton, &QPushButton::clicked, this, &FileTypeSettingsDialog::onClearAll);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    if (m_controller) {
        connect(m_controller, &commands::FileTypeController::rulesChanged, this,
                &FileTypeSettingsDialog::reload);
    }

    clearForm();
    reload();
}

void FileTypeSettingsDialog::reload()
{
    if (!m_controller) {
        return;
    }
    const QString keep = m_editingSuffix;
    bool keepFound = false;
    {
        const QSignalBlocker blocker(m_list);
        m_list->clear();
        const QList<domain::FileTypeRule> rules = m_controller->rules();
        for (const domain::FileTypeRule &rule : rules) {
            const QString summary = rule.command.isEmpty()
                                        ? tr("%1 — %2").arg(rule.suffix, domain::kindTitle(rule.kind))
                                        : tr("%1 — %2 · %3")
                                              .arg(rule.suffix, domain::kindTitle(rule.kind),
                                                   rule.command);
            auto *item = new QListWidgetItem(summary, m_list);
            item->setData(Qt::UserRole, rule.suffix);
            if (rule.suffix == keep) {
                keepFound = true;
                m_list->setCurrentItem(item);
            }
        }
        if (m_list->count() == 0) {
            auto *empty = new QListWidgetItem(tr("（暂无自定义规则）"), m_list);
            empty->setFlags(Qt::NoItemFlags);
        }
    }
    if (!keep.isEmpty() && !keepFound) {
        m_editingSuffix.clear();
        clearForm();
    }
    updateButtons();
}

void FileTypeSettingsDialog::fillForm(const QString &suffix)
{
    if (!m_controller) {
        return;
    }
    const domain::FileTypeRule rule = m_controller->ruleForSuffix(suffix);
    if (rule.suffix.isEmpty()) {
        return;
    }
    m_editingSuffix = rule.suffix;
    m_suffixEdit->setText(rule.suffix);
    const int index = m_kindCombo->findData(static_cast<int>(rule.kind));
    if (index >= 0) {
        m_kindCombo->setCurrentIndex(index);
    }
    m_iconEdit->setText(rule.iconName);
    m_colorEdit->setText(rule.color);
    m_commandEdit->setText(rule.command);
    m_argsEdit->setPlainText(rule.arguments.join(QLatin1Char('\n')));
    m_modeLabel->setText(tr("正在编辑：%1").arg(rule.suffix));
    updateButtons();
}

void FileTypeSettingsDialog::clearForm()
{
    m_editingSuffix.clear();
    m_suffixEdit->clear();
    if (m_kindCombo->count() > 0) {
        const int other = m_kindCombo->findData(static_cast<int>(domain::FileKind::Other));
        m_kindCombo->setCurrentIndex(other >= 0 ? other : 0);
    }
    m_iconEdit->clear();
    m_colorEdit->clear();
    m_commandEdit->clear();
    m_argsEdit->clear();
    m_modeLabel->setText(tr("新建文件类型"));
    updateButtons();
}

void FileTypeSettingsDialog::selectSuffix(const QString &suffix)
{
    const QSignalBlocker blocker(m_list);
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem *item = m_list->item(i);
        if (item->data(Qt::UserRole).toString() == suffix) {
            m_list->setCurrentItem(item);
            break;
        }
    }
}

QStringList FileTypeSettingsDialog::formArguments() const
{
    QStringList result;
    const QStringList lines = m_argsEdit->toPlainText().split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            result.append(trimmed);
        }
    }
    return result;
}

void FileTypeSettingsDialog::updateButtons()
{
    const bool hasEditing = !m_editingSuffix.isEmpty();
    if (m_deleteButton) {
        m_deleteButton->setEnabled(hasEditing);
    }
}

void FileTypeSettingsDialog::showError(const QString &title, const QString &error)
{
    QMessageBox::warning(this, title, error.isEmpty() ? tr("操作失败") : error);
}

} // namespace ui
} // namespace miaolan
