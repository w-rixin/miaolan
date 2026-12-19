#include "ui/dialogs/TextEditorDialog.h"

#include "commands/TextEditController.h"

#include <QDialogButtonBox>
#include <QFont>
#include <QKeySequence>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QWidget>

namespace miaolan {
namespace ui {

TextEditorDialog::TextEditorDialog(const QString &path, const QString &displayName,
                                   const QString &text, bool hadBom, QWidget *parent)
    : QDialog(parent),
      m_path(path),
      m_hadBom(hadBom)
{
    setWindowTitle(tr("编辑 — %1").arg(displayName));
    resize(760, 520);

    m_edit = new QPlainTextEdit(this);
    m_edit->setPlainText(text);
    m_edit->document()->setModified(false);
    // 等宽字体更适合脚本与代码编辑。
    QFont font = m_edit->font();
    font.setFamily(QStringLiteral("Monospace"));
    font.setStyleHint(QFont::TypeWriter);
    m_edit->setFont(font);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("editorStatus"));

    auto *buttons = new QDialogButtonBox(this);
    m_saveButton = buttons->addButton(tr("保存"), QDialogButtonBox::AcceptRole);
    buttons->addButton(tr("取消"), QDialogButtonBox::RejectRole);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_edit);
    layout->addWidget(m_status);
    layout->addWidget(buttons);
    setLayout(layout);

    connect(m_edit, &QPlainTextEdit::modificationChanged, this,
            &TextEditorDialog::onTextChanged);
    connect(buttons, &QDialogButtonBox::accepted, this, &TextEditorDialog::save);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // Ctrl+S 保存。
    auto *saveShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+S")), this);
    connect(saveShortcut, &QShortcut::activated, this, &TextEditorDialog::save);

    onTextChanged();
}

void TextEditorDialog::onTextChanged()
{
    const int lines = m_edit->document()->blockCount();
    const int chars = m_edit->toPlainText().size();
    m_status->setText(tr("%1 行 · %2 字符%3")
                          .arg(lines)
                          .arg(chars)
                          .arg(m_edit->document()->isModified() ? tr(" · 未保存") : QString()));
}

void TextEditorDialog::save()
{
    QString error;
    if (!commands::TextEditController::write(m_path, m_edit->toPlainText(), m_hadBom, &error)) {
        QMessageBox::warning(this, tr("保存失败"), error);
        return;
    }
    m_saved = true;
    m_savedPath = m_path;
    m_edit->document()->setModified(false);
    accept();
}

} // namespace ui
} // namespace miaolan
