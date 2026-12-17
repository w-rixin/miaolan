#include "ui/dialogs/CompressDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

CompressDialog::CompressDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("压缩"));
    setModal(true);
    setMinimumWidth(400);

    auto *layout = new QVBoxLayout(this);
    auto *hint = new QLabel(
        tr("选择压缩格式与选项，压缩文件将保存在当前文件夹。"), this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *form = new QFormLayout();

    m_formatCombo = new QComboBox(this);
    m_formatCombo->addItem(QStringLiteral("ZIP (.zip)"), QStringLiteral("zip"));
    m_formatCombo->addItem(QStringLiteral("7-Zip (.7z)"), QStringLiteral("7z"));
    m_formatCombo->addItem(QStringLiteral("gzip 压缩 tar (.tar.gz)"), QStringLiteral("tar.gz"));
    m_formatCombo->addItem(QStringLiteral("tar 归档 (.tar)"), QStringLiteral("tar"));
    form->addRow(tr("格式(&F)："), m_formatCombo);

    m_levelCombo = new QComboBox(this);
    m_levelCombo->addItem(tr("存储（最快，不压缩）"), 0);
    m_levelCombo->addItem(tr("快速"), 1);
    m_levelCombo->addItem(tr("较快"), 3);
    m_levelCombo->addItem(tr("标准"), 6);
    m_levelCombo->addItem(tr("最大（最慢）"), 9);
    m_levelCombo->setCurrentIndex(3);
    form->addRow(tr("压缩级别(&L)："), m_levelCombo);

    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setPlaceholderText(tr("仅 ZIP 格式支持密码"));
    form->addRow(tr("密码(&P)："), m_passwordEdit);

    m_showPassword = new QCheckBox(tr("显示密码"), this);
    form->addRow(QString(), m_showPassword);

    layout->addLayout(form);

    m_hintLabel = new QLabel(
        tr("提示：密码仅对 ZIP 生效（ZipCrypto，兼容性好但强度有限）；"
           "7z / tar.gz 不加密。压缩级别由 libarchive 应用。"), this);
    m_hintLabel->setWordWrap(true);
    m_hintLabel->setEnabled(false);
    layout->addWidget(m_hintLabel);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Horizontal, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("压缩"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    layout->addWidget(buttons);

    connect(m_formatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &CompressDialog::onFormatChanged);
    connect(m_showPassword, &QCheckBox::toggled, this, [this](bool on) {
        m_passwordEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    onFormatChanged();
}

void CompressDialog::onFormatChanged()
{
    const QString fmt = m_formatCombo->currentData().toString();
    const bool zip = fmt == QStringLiteral("zip");
    m_passwordEdit->setEnabled(zip);
    if (m_showPassword) {
        m_showPassword->setEnabled(zip);
    }
    if (!zip) {
        m_passwordEdit->clear();
    }
}

QString CompressDialog::format() const
{
    return m_formatCombo ? m_formatCombo->currentData().toString() : QStringLiteral("zip");
}

int CompressDialog::level() const
{
    return m_levelCombo ? m_levelCombo->currentData().toInt() : 6;
}

QString CompressDialog::password() const
{
    return m_passwordEdit ? m_passwordEdit->text() : QString();
}

} // namespace ui
} // namespace miaolan
