#include "ui/mainwindow/MainWindow.h"

#include "commands/AppearanceController.h"
#include "domain/ViewTypes.h"
#include "ui/fileview/FileView.h"
#include "ui/pane/PaneWidget.h"

#include <QAction>
#include <QActionGroup>
#include <QMenu>

namespace miaolan {
namespace ui {

void MainWindow::registerDensityMenu(QMenu *viewMenu)
{
    if (!viewMenu || !m_appearance) {
        return;
    }
    QMenu *densityMenu = viewMenu->addMenu(tr("行高与图标(&D)"));
    m_densityGroup = new QActionGroup(densityMenu);
    m_densityGroup->setExclusive(true);
    struct Entry {
        int value;
        const char *label;
    };
    const Entry entries[] = {
        {domain::kDensityCompact, QT_TRANSLATE_NOOP("MainWindow", "紧凑")},
        {domain::kDensityNormal, QT_TRANSLATE_NOOP("MainWindow", "标准")},
        {domain::kDensityRelaxed, QT_TRANSLATE_NOOP("MainWindow", "宽松")},
    };
    for (const Entry &entry : entries) {
        QAction *action = densityMenu->addAction(tr(entry.label));
        action->setCheckable(true);
        action->setData(entry.value);
        m_densityGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, action]() {
            m_appearance->setDensity(action->data().toInt());
        });
    }
    connect(m_appearance, &commands::AppearanceController::viewDensityChanged, this,
            &MainWindow::applyViewDensity);

    // 界面字体档位：0 跟随系统，其余 9/10/11/12/14/16/18 磅。
    QMenu *fontMenu = densityMenu->addMenu(tr("界面字体(&F)"));
    m_fontGroup = new QActionGroup(fontMenu);
    m_fontGroup->setExclusive(true);
    const int fontSizes[] = {0, 9, 10, 11, 12, 14, 16, 18};
    for (int size : fontSizes) {
        const QString label = size == 0 ? tr("跟随系统")
                                        : tr("%1 磅").arg(size);
        QAction *action = fontMenu->addAction(label);
        action->setCheckable(true);
        action->setData(size);
        m_fontGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, action]() {
            m_appearance->setUiFontPointSize(action->data().toInt());
        });
    }
    connect(m_appearance, &commands::AppearanceController::uiFontChanged, this,
            &MainWindow::applyViewDensity);

    densityMenu->addSeparator();
    QMenu *iconPresetMenu = densityMenu->addMenu(tr("大图标尺寸"));
    iconPresetMenu->addAction(bindCommand(QStringLiteral("view.icon_size.small")));
    iconPresetMenu->addAction(bindCommand(QStringLiteral("view.icon_size.normal")));
    iconPresetMenu->addAction(bindCommand(QStringLiteral("view.icon_size.large")));
    QAction *resetIconSize = densityMenu->addAction(tr("恢复默认图标大小"));
    connect(resetIconSize, &QAction::triggered, this,
            [this]() { m_appearance->setIconSide(0); });

    m_fadeAction = densityMenu->addAction(tr("切换目录淡入动画"));
    m_fadeAction->setCheckable(true);
    m_fadeAction->setChecked(m_appearance->navigateFade());
    connect(m_fadeAction, &QAction::triggered, this, [this](bool checked) {
        m_appearance->setNavigateFade(checked);
        applyViewDensity();
    });

    applyViewDensity();
}

void MainWindow::applyViewDensity()
{
    if (!m_appearance) {
        return;
    }
    const int density = m_appearance->density();
    const int rowHeight = domain::rowHeightForDensityAndFont(density,
                                                             m_appearance->uiFontPointSize());
    const int iconSide = m_appearance->iconSide() > 0 ? m_appearance->iconSide()
                                                     : domain::iconSideForDensity(density);
    if (m_leftPane) {
        m_leftPane->applyViewAppearance(rowHeight, iconSide);
        m_leftPane->setNavigateFade(m_appearance->navigateFade());
    }
    if (m_rightPane) {
        m_rightPane->applyViewAppearance(rowHeight, iconSide);
        m_rightPane->setNavigateFade(m_appearance->navigateFade());
    }
    if (m_fadeAction) {
        m_fadeAction->setChecked(m_appearance->navigateFade());
    }
    if (m_densityGroup) {
        const QList<QAction *> actions = m_densityGroup->actions();
        for (QAction *action : actions) {
            action->setChecked(action->data().toInt() == density);
        }
    }
    if (m_fontGroup) {
        const QList<QAction *> actions = m_fontGroup->actions();
        for (QAction *action : actions) {
            action->setChecked(action->data().toInt() == m_appearance->uiFontPointSize());
        }
    }
}

void MainWindow::connectDensitySignals()
{
    if (!m_appearance) {
        return;
    }
    auto hook = [this](PaneWidget *pane) {
        if (!pane || !pane->fileView()) {
            return;
        }
        connect(pane->fileView(), &FileView::iconSizeWheeled, this, [this](int delta) {
            const int base = m_appearance->iconSide() > 0
                                 ? m_appearance->iconSide()
                                 : domain::iconSideForDensity(m_appearance->density());
            m_appearance->setIconSide(base + delta * 4);
        });
    };
    hook(m_leftPane);
    hook(m_rightPane);
}

} // namespace ui
} // miaolan
