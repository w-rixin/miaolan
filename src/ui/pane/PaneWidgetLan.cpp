#include "ui/pane/PaneWidget.h"

#include "commands/LanController.h"
#include "commands/PaneController.h"
#include "domain/ViewTypes.h"
#include "ui/fileview/FileView.h"

#include <QBoxLayout>
#include <QButtonGroup>
#include <QIcon>
#include <QToolButton>

namespace miaolan {
namespace ui {

void PaneWidget::setupLanButton(QBoxLayout *statusRow, QButtonGroup *modeGroup)
{
    m_transferButton = new QToolButton(this);
    m_transferButton->setText(tr("传输"));
    m_transferButton->setToolTip(tr("局域网快传：发现即可发送（无需配对）"));
    m_transferButton->setCheckable(true);
    m_transferButton->setAutoRaise(true);
    m_transferButton->setIcon(QIcon::fromTheme(QStringLiteral("network-workgroup")));
    m_transferButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    if (modeGroup) {
        modeGroup->addButton(m_transferButton);
    }
    if (statusRow) {
        statusRow->addWidget(m_transferButton);
    }
    connect(m_transferButton, &QToolButton::clicked, this, [this]() {
        if (commands::PaneController *ctrl = controller()) {
            ctrl->setViewMode(domain::ViewMode::Transfer);
        }
    });
}

void PaneWidget::setLanController(commands::LanController *controller)
{
    m_lanController = controller;
    if (m_fileView) {
        m_fileView->setLanController(controller);
    }
}

} // namespace ui
} // namespace miaolan
