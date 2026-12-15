#include "ui/dialogs/ConflictDialog.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

ConflictDialog::ConflictDialog(const QString &sourcePath, const QString &targetPath,
                               QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("目标已存在"));
    setModal(true);

    auto *layout = new QVBoxLayout(this);
    auto *message = new QLabel(
        tr("目标位置已存在同名项目：\n\n%1\n\n要如何处理？\n源项目：%2")
            .arg(targetPath, sourcePath),
        this);
    message->setWordWrap(true);
    message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(message);

    m_applyAll = new QCheckBox(tr("对后续冲突使用相同处理"), this);
    layout->addWidget(m_applyAll);

    auto *buttons = new QHBoxLayout();
    buttons->addStretch();
    auto *skipButton = new QPushButton(tr("跳过"), this);
    auto *renameButton = new QPushButton(tr("保留两者"), this);
    auto *overwriteButton = new QPushButton(tr("覆盖"), this);
    overwriteButton->setDefault(true);
    buttons->addWidget(skipButton);
    buttons->addWidget(renameButton);
    buttons->addWidget(overwriteButton);
    layout->addLayout(buttons);

    connect(skipButton, &QPushButton::clicked, this, [this]() {
        m_choice = domain::ConflictChoice::Skip;
        accept();
    });
    connect(renameButton, &QPushButton::clicked, this, [this]() {
        m_choice = domain::ConflictChoice::RenameNew;
        accept();
    });
    connect(overwriteButton, &QPushButton::clicked, this, [this]() {
        m_choice = domain::ConflictChoice::Overwrite;
        accept();
    });
}

bool ConflictDialog::applyToAll() const
{
    return m_applyAll && m_applyAll->isChecked();
}

} // namespace ui
} // namespace miaolan
