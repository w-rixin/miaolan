#include "ui/mainwindow/MainWindow.h"

#include "commands/IntegrationController.h"

#include <QAction>
#include <QFileDialog>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSignalBlocker>

namespace miaolan {
namespace ui {

void MainWindow::registerToolsMenu()
{
    QMenu *toolsMenu = menuBar()->addMenu(tr("工具(&T)"));

    QAction *shortcutAction = toolsMenu->addAction(tr("快捷键设置…"));
    connect(shortcutAction, &QAction::triggered, this, &MainWindow::openShortcutSettings);
    QAction *toolbarAction = toolsMenu->addAction(tr("工具栏设置…"));
    connect(toolbarAction, &QAction::triggered, this, &MainWindow::openToolbarSettings);
    toolsMenu->addSeparator();

    m_defaultManagerAction = toolsMenu->addAction(tr("设为默认文件管理器"));
    m_defaultManagerAction->setCheckable(true);
    m_defaultManagerAction->setToolTip(tr("把「秒览」注册为打开文件夹的默认程序；取消勾选即撤销注册"));
    connect(m_defaultManagerAction, &QAction::triggered, this, [this](bool checked) {
        QString error;
        if (m_integration && m_integration->setDefaultFileManager(checked, &error)) {
            return;
        }
        QMessageBox::warning(this, tr("设置默认文件管理器失败"),
                             error.isEmpty() ? tr("无法写入 mimeapps.list") : error);
        syncToolsMenu();
    });
    toolsMenu->addSeparator();

    QAction *exportAction = toolsMenu->addAction(tr("导出配置…"));
    connect(exportAction, &QAction::triggered, this, [this]() {
        if (!m_integration) {
            return;
        }
        const QString path = QFileDialog::getSaveFileName(
            this, tr("导出配置"), QStringLiteral("miaolan-config.json"),
            tr("JSON 文件 (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        QString error;
        if (m_integration->exportConfig(path, &error)) {
            QMessageBox::information(this, tr("导出配置"), tr("已导出到：%1").arg(path));
        } else {
            QMessageBox::warning(this, tr("导出配置失败"), error);
        }
    });

    QAction *importAction = toolsMenu->addAction(tr("导入配置…"));
    connect(importAction, &QAction::triggered, this, [this]() {
        if (!m_integration) {
            return;
        }
        const QString path = QFileDialog::getOpenFileName(this, tr("导入配置"), QString(),
                                                          tr("JSON 文件 (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        QString error;
        if (m_integration->importConfig(path, &error)) {
            QMessageBox::information(this, tr("导入配置"),
                                     tr("配置已导入，重启秒览后生效。"));
        } else {
            QMessageBox::warning(this, tr("导入配置失败"), error);
        }
    });

    connect(toolsMenu, &QMenu::aboutToShow, this, &MainWindow::syncToolsMenu);
    syncToolsMenu();
}

void MainWindow::syncToolsMenu()
{
    if (!m_defaultManagerAction || !m_integration) {
        return;
    }
    const QSignalBlocker blocker(m_defaultManagerAction);
    m_defaultManagerAction->setChecked(m_integration->isDefaultFileManager());
}

} // namespace ui
} // namespace miaolan
