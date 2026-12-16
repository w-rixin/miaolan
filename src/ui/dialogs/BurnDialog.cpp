#include "ui/dialogs/BurnDialog.h"

#include "commands/FileActions.h"

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QVariant>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

BurnDialog::BurnDialog(const QStringList &paths, const QString &destDir, QWidget *parent)
    : QDialog(parent), m_paths(paths), m_destDir(destDir)
{
    setWindowTitle(tr("刻录"));
    setModal(true);
    setMinimumWidth(420);

    auto *layout = new QVBoxLayout(this);
    auto *summary = new QLabel(
        tr("将 %1 个项目制作成 ISO 镜像或刻录到光盘。\n镜像保存位置：%2").arg(m_paths.size()).arg(m_destDir),
        this);
    summary->setWordWrap(true);
    layout->addWidget(summary);

    auto *form = new QFormLayout();
    m_labelEdit = new QLineEdit(QStringLiteral("MIAOLAN"), this);
    form->addRow(tr("光盘卷标："), m_labelEdit);

    m_isoRadio = new QRadioButton(tr("制作 ISO 镜像（保存到当前文件夹）"), this);
    m_discRadio = new QRadioButton(tr("直接刻录到光盘"), this);
    m_isoRadio->setChecked(true);
    form->addRow(tr("方式："), m_isoRadio);
    form->addRow(QString(), m_discRadio);

    m_driveCombo = new QComboBox(this);
    const QList<commands::FileActions::BurnDevice> drives = commands::FileActions::burnDevices();
    for (const commands::FileActions::BurnDevice &drive : drives) {
        const QString label = drive.model.isEmpty()
                                  ? drive.device
                                  : QStringLiteral("%1 (%2)").arg(drive.device, drive.model);
        m_driveCombo->addItem(label, drive.device);
    }
    if (drives.isEmpty()) {
        m_driveCombo->addItem(tr("未检测到光驱"), QString());
    }
    form->addRow(tr("光驱："), m_driveCombo);
    layout->addLayout(form);

    QStringList hints;
    const bool isoOk = !commands::FileActions::isoBackend().isEmpty();
    const bool discOk = !commands::FileActions::discBackend().isEmpty() && !drives.isEmpty();
    if (!isoOk) {
        m_isoRadio->setEnabled(false);
    }
    if (!discOk) {
        m_discRadio->setEnabled(false);
        if (drives.isEmpty()) {
            hints.append(tr("未检测到光驱（/dev/sr*），可先制作 ISO 镜像。"));
        }
    }
    if (!isoOk && !discOk) {
        hints.append(tr("未找到刻录工具，请先安装 xorriso（或 genisoimage）。"));
    }
    if (!discOk && isoOk && !m_discRadio->isEnabled()) {
        hints.append(tr("未安装 xorriso，无法直接刻录光盘。"));
    }
    m_hintLabel = new QLabel(hints.join(QLatin1Char('\n')), this);
    m_hintLabel->setWordWrap(true);
    m_hintLabel->setVisible(!hints.isEmpty());
    layout->addWidget(m_hintLabel);

    if (!isoOk && discOk) {
        m_discRadio->setChecked(true);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    if (buttons->button(QDialogButtonBox::Ok)) {
        buttons->button(QDialogButtonBox::Ok)->setText(tr("开始"));
    }
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &BurnDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_isoRadio, &QRadioButton::toggled, this, &BurnDialog::updateMode);
    updateMode();
}

void BurnDialog::updateMode()
{
    if (m_driveCombo) {
        m_driveCombo->setEnabled(m_discRadio && m_discRadio->isChecked());
    }
}

void BurnDialog::onAccept()
{
    const QString label = m_labelEdit ? m_labelEdit->text().trimmed() : QString();
    QString output;
    QString error;
    bool ok = false;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    if (m_isoRadio && m_isoRadio->isChecked()) {
        const QString isoPath =
            commands::FileActions::uniqueIsoPath(m_paths, m_destDir, label.isEmpty() ? QStringLiteral("MIAOLAN") : label);
        ok = commands::FileActions::createIso(m_paths, isoPath, label, &output, &error);
        QApplication::restoreOverrideCursor();
        if (ok) {
            QMessageBox::information(this, tr("制作完成"),
                                     tr("ISO 镜像已生成：\n%1").arg(isoPath));
        } else {
            QMessageBox::warning(this, tr("制作失败"), error);
        }
    } else {
        const QString device = m_driveCombo ? m_driveCombo->currentData().toString() : QString();
        ok = commands::FileActions::burnDisc(m_paths, device, label, &output, &error);
        QApplication::restoreOverrideCursor();
        if (ok) {
            QMessageBox::information(this, tr("刻录完成"), tr("刻录任务已完成。"));
        } else {
            QMessageBox::warning(this, tr("刻录失败"), error);
        }
    }
    if (ok) {
        accept();
    }
}

} // namespace ui
} // namespace miaolan
