#include "ui/dialogs/PropertiesDialog.h"

#include "commands/FileActions.h"
#include "domain/AttributeChanges.h"

#include <QCheckBox>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpacerItem>
#include <QStringList>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {
namespace {

QStringList permissionLabels()
{
    return QStringList{QStringLiteral("属主读"), QStringLiteral("属主写"), QStringLiteral("属主执行"),
                       QStringLiteral("属组读"), QStringLiteral("属组写"), QStringLiteral("属组执行"),
                       QStringLiteral("其他读"), QStringLiteral("其他写"), QStringLiteral("其他执行")};
}

} // namespace

void PropertiesDialog::buildEditor(QVBoxLayout *root)
{
    const domain::EntryProperties *first = nullptr;
    for (const domain::EntryProperties &item : m_items) {
        if (item.exists) {
            first = &item;
            break;
        }
    }
    auto *group = new QGroupBox(tr("修改属性（应用到选中的 %1 个项目）").arg(m_items.size()), this);
    auto *grid = new QGridLayout(group);
    grid->setColumnStretch(1, 1);
    root->addWidget(group);

    auto *permRow = new QHBoxLayout();
    m_modeCheck = new QCheckBox(tr("权限"), group);
    m_modeCheck->setToolTip(tr("修改权限位（rwxrwxrwx），不勾选则不修改权限"));
    permRow->addWidget(m_modeCheck);
    const QStringList labels = permissionLabels();
    const quint32 initialMode = first ? (first->mode & 0777u) : 0644u;
    for (int i = 0; i < 9; ++i) {
        if (i == 3 || i == 6) {
            permRow->addSpacerItem(new QSpacerItem(10, 1));
        }
        auto *box = new QCheckBox(labels.at(i), group);
        box->setChecked((initialMode & (static_cast<quint32>(1) << (8 - i))) != 0);
        box->setEnabled(false);
        permRow->addWidget(box);
        m_permChecks[i] = box;
    }
    permRow->addStretch(1);
    grid->addLayout(permRow, 0, 0, 1, 2);
    connect(m_modeCheck, &QCheckBox::toggled, this, [this](bool on) {
        for (QCheckBox *box : m_permChecks) {
            if (box) {
                box->setEnabled(on);
            }
        }
    });

    m_ownerCheck = new QCheckBox(tr("所有者"), group);
    m_ownerEdit = new QLineEdit(group);
    m_ownerEdit->setPlaceholderText(tr("用户名或数字 UID"));
    m_ownerEdit->setText(first ? first->owner : QString());
    m_ownerEdit->setEnabled(false);
    grid->addWidget(m_ownerCheck, 1, 0);
    grid->addWidget(m_ownerEdit, 1, 1);
    connect(m_ownerCheck, &QCheckBox::toggled, m_ownerEdit, &QWidget::setEnabled);

    m_groupCheck = new QCheckBox(tr("属组"), group);
    m_groupEdit = new QLineEdit(group);
    m_groupEdit->setPlaceholderText(tr("组名或数字 GID"));
    m_groupEdit->setText(first ? first->group : QString());
    m_groupEdit->setEnabled(false);
    grid->addWidget(m_groupCheck, 2, 0);
    grid->addWidget(m_groupEdit, 2, 1);
    connect(m_groupCheck, &QCheckBox::toggled, m_groupEdit, &QWidget::setEnabled);

    m_timeCheck = new QCheckBox(tr("修改时间"), group);
    m_timeEdit = new QDateTimeEdit(group);
    m_timeEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_timeEdit->setCalendarPopup(true);
    m_timeEdit->setDateTime(first ? QDateTime::fromSecsSinceEpoch(first->modifiedSecs)
                                  : QDateTime::currentDateTime());
    m_timeEdit->setEnabled(false);
    grid->addWidget(m_timeCheck, 3, 0);
    grid->addWidget(m_timeEdit, 3, 1);
    connect(m_timeCheck, &QCheckBox::toggled, m_timeEdit, &QWidget::setEnabled);

    auto *hint =
        new QLabel(tr("仅勾选的项会被修改；所有者/属组通常需要管理员权限；符号链接不参与修改。"),
                   group);
    hint->setWordWrap(true);
    grid->addWidget(hint, 4, 0, 1, 2);
}

void PropertiesDialog::applyChanges()
{
    QStringList paths;
    for (const domain::EntryProperties &item : m_items) {
        if (item.exists) {
            paths.append(item.path);
        }
    }
    if (paths.isEmpty()) {
        QMessageBox::information(this, tr("修改属性"), tr("没有可修改的项目。"));
        return;
    }
    domain::AttributeChanges changes;
    changes.changeMode = m_modeCheck->isChecked();
    quint32 mode = 0;
    for (int i = 0; i < 9; ++i) {
        if (m_permChecks[i] && m_permChecks[i]->isChecked()) {
            mode |= (static_cast<quint32>(1) << (8 - i));
        }
    }
    changes.mode = mode;
    changes.changeOwner = m_ownerCheck->isChecked();
    changes.owner = m_ownerEdit->text();
    changes.changeGroup = m_groupCheck->isChecked();
    changes.group = m_groupEdit->text();
    changes.changeModified = m_timeCheck->isChecked();
    changes.modifiedSecs = m_timeEdit->dateTime().toSecsSinceEpoch();

    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;
    if (!commands::FileActions::applyAttributes(paths, changes, &succeeded, &failed, &firstError,
                                                &error)) {
        QMessageBox::warning(this, tr("无法应用修改"),
                             error.isEmpty() ? tr("属性设置无效") : error);
        return;
    }
    if (failed == 0) {
        QMessageBox::information(this, tr("属性已更新"),
                                 tr("已修改 %1 个项目的属性。").arg(succeeded));
    } else {
        QMessageBox::warning(this, tr("部分修改失败"),
                             tr("已修改 %1 个项目，%2 个失败：\n%3")
                                 .arg(succeeded)
                                 .arg(failed)
                                 .arg(firstError));
    }
    accept();
}

} // namespace ui
} // namespace miaolan
