#include "ui/dialogs/PropertiesDialog.h"

#include "infra/FormatUtils.h"
#include "infra/PathUtils.h"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QFormLayout>
#include <QLabel>
#include <QStringList>
#include <QVBoxLayout>

#include <sys/stat.h>

namespace miaolan {
namespace ui {
namespace {

QString permissionText(quint32 mode)
{
    QString text = (mode & S_IFMT) == S_IFDIR ? QStringLiteral("d") : QStringLiteral("-");
    const char *flags = "rwxrwxrwx";
    for (int bit = 0; bit < 9; ++bit) {
        const quint32 mask = static_cast<quint32>(1) << (8 - bit);
        text.append((mode & mask) ? QLatin1Char(flags[bit]) : QLatin1Char('-'));
    }
    return text;
}

QString parentPathOf(const QString &rawPath)
{
    const QString cleaned = path::clean(rawPath);
    const int slash = cleaned.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return QStringLiteral("/");
    }
    return cleaned.left(slash);
}

} // namespace

PropertiesDialog::PropertiesDialog(const QList<domain::EntryProperties> &items, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(items.size() == 1 ? tr("属性") : tr("属性（%1 个项目）").arg(items.size()));
    m_items = items;
    setModal(true);
    resize(560, 520);

    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    root->addLayout(form);

    auto addRow = [this, form](const QString &label, const QString &value) {
        auto *valueLabel = new QLabel(value, this);
        valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        valueLabel->setWordWrap(true);
        form->addRow(label, valueLabel);
    };

    if (items.size() == 1) {
        const domain::EntryProperties &item = items.first();
        if (!item.exists) {
            addRow(tr("路径："), item.path);
            addRow(tr("错误："), item.error);
        } else {
            addRow(tr("名称："), item.name);
            addRow(tr("位置："), parentPathOf(item.path));
            QString kind = item.isDir ? tr("文件夹")
                                      : (item.isSymlink ? tr("符号链接") : tr("文件"));
            addRow(tr("类型："), kind);
            if (!item.isDir && !item.isSymlink) {
                addRow(tr("大小："), infra::formatByteSize(item.size));
            }
            addRow(tr("修改时间："), infra::formatModifiedTime(item.modifiedSecs));
            addRow(tr("权限："), permissionText(item.mode));
            addRow(tr("所有者："), QStringLiteral("%1 / %2").arg(item.owner, item.group));
            if (item.isSymlink) {
                addRow(tr("链接目标："), item.linkTarget);
            }
        }
    } else {
        qint64 totalSize = 0;
        QStringList names;
        for (const domain::EntryProperties &item : items) {
            if (item.exists && !item.isDir) {
                totalSize += item.size;
            }
            if (names.size() < 30) {
                names.append(item.name);
            }
        }
        addRow(tr("项目数："), QString::number(items.size()));
        addRow(tr("总大小（文件）："), infra::formatByteSize(totalSize));
        addRow(tr("包含："), names.join(QStringLiteral("、")));
    }

    bool anyExists = false;
    for (const domain::EntryProperties &item : items) {
        if (item.exists) {
            anyExists = true;
            break;
        }
    }
    if (anyExists) {
        buildEditor(root);
    }

    root->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    if (anyExists) {
        QPushButton *applyButton = buttons->addButton(tr("应用"), QDialogButtonBox::ApplyRole);
        connect(applyButton, &QPushButton::clicked, this, &PropertiesDialog::applyChanges);
    }
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

} // namespace ui
} // namespace miaolan
