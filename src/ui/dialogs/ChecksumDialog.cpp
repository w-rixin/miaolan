#include "ui/dialogs/ChecksumDialog.h"

#include "commands/FileActions.h"
#include "infra/FormatUtils.h"
#include "infra/PathUtils.h"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

ChecksumDialog::ChecksumDialog(const QString &path, QWidget *parent)
    : QDialog(parent), m_path(path)
{
    setWindowTitle(tr("文件摘要"));
    setModal(true);
    resize(680, 380);

    auto *root = new QVBoxLayout(this);
    m_fileLabel = new QLabel(this);
    m_fileLabel->setWordWrap(true);
    root->addWidget(m_fileLabel);

    m_text = new QPlainTextEdit(this);
    m_text->setReadOnly(true);
    m_text->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_text->setMinimumHeight(150);
    root->addWidget(m_text, 1);

    m_checkLabel = new QLabel(this);
    m_checkLabel->setWordWrap(true);
    root->addWidget(m_checkLabel);

    auto *buttonRow = new QHBoxLayout;
    m_recomputeButton = new QPushButton(tr("重新计算"), this);
    auto *copyAllButton = new QPushButton(tr("复制全部"), this);
    auto *copyMd5Button = new QPushButton(QStringLiteral("复制 MD5"), this);
    buttonRow->addWidget(m_recomputeButton);
    buttonRow->addWidget(copyAllButton);
    buttonRow->addWidget(copyMd5Button);
    buttonRow->addStretch(1);
    root->addLayout(buttonRow);

    auto *closeButton =
        new QDialogButtonBox(QDialogButtonBox::Close, Qt::Horizontal, this);
    root->addWidget(closeButton);

    connect(m_recomputeButton, &QPushButton::clicked, this, &ChecksumDialog::recompute);
    connect(copyAllButton, &QPushButton::clicked, this, &ChecksumDialog::copyAll);
    connect(copyMd5Button, &QPushButton::clicked, this,
            [this]() { copyOne(m_values.md5); });
    connect(closeButton, &QDialogButtonBox::rejected, this, &QDialog::reject);

    recompute();
}

void ChecksumDialog::recompute()
{
    const QFileInfo info(m_path);
    m_error.clear();
    m_ok = commands::FileActions::checksums(m_path, &m_values, &m_error);
    m_checks = infra::checkSidecars(m_path, m_values);
    render();
}

void ChecksumDialog::render()
{
    m_fileLabel->setText(tr("<b>%1</b>　%2")
                             .arg(path::displayName(m_path),
                                  infra::formatByteSize(commands::FileActions::inspect(m_path).size)));

    if (!m_ok) {
        m_text->setPlainText(tr("计算失败：%1").arg(m_error));
        m_checkLabel->setText(QString());
        m_recomputeButton->setEnabled(true);
        return;
    }

    const QString body =
        QStringLiteral("MD5    %1\nSHA1   %2\nSHA256 %3")
            .arg(m_values.md5, m_values.sha1, m_values.sha256);
    m_text->setPlainText(body);

    if (m_checks.isEmpty()) {
        m_checkLabel->setText(tr("未找到同目录的 .md5 / .sha1 / .sha256 校验文件。"));
    } else {
        QStringList lines;
        for (const infra::SidecarCheck &check : m_checks) {
            const QString kind = check.kind == infra::ChecksumKind::Md5     ? QStringLiteral("MD5")
                                 : check.kind == infra::ChecksumKind::Sha1 ? QStringLiteral("SHA1")
                                                                           : QStringLiteral("SHA256");
            lines.append(tr("%1 · %2：%3")
                             .arg(kind, path::displayName(check.file),
                                  check.matched ? tr("匹配 ✓") : tr("不匹配 ✗")));
        }
        m_checkLabel->setText(lines.join(QLatin1Char('\n')));
    }
}

void ChecksumDialog::copyAll()
{
    if (!m_ok) {
        return;
    }
    const QString body = QStringLiteral("MD5    %1\nSHA1   %2\nSHA256 %3\n  %4")
                             .arg(m_values.md5, m_values.sha1, m_values.sha256, m_path);
    QApplication::clipboard()->setText(body);
}

void ChecksumDialog::copyOne(const QString &text)
{
    if (!text.isEmpty()) {
        QApplication::clipboard()->setText(text);
    }
}

} // namespace ui
} // namespace miaolan
