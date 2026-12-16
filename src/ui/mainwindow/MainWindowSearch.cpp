#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "commands/FindToolsController.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/RemoteModels.h"
#include "ui/dialogs/DuplicateFilesDialog.h"
#include "ui/dialogs/RecursiveFindDialog.h"
#include "ui/quicksearch/QuickSearchPanel.h"

#include <QAction>
#include <QMenu>
#include <QMessageBox>
#include <QString>

namespace miaolan {
namespace ui {

void MainWindow::registerFindToolsMenu(QMenu *searchMenu)
{
    if (!searchMenu) {
        return;
    }
    QAction *recursiveAction = searchMenu->addAction(tr("递归查找…"));
    connect(recursiveAction, &QAction::triggered, this, &MainWindow::showRecursiveFind);
    QAction *duplicateAction = searchMenu->addAction(tr("重复文件…"));
    connect(duplicateAction, &QAction::triggered, this, &MainWindow::showDuplicateFind);
}

void MainWindow::searchInCurrentFolder()
{
    commands::PaneController *pane = activePane();
    const QString path =
        (pane && !pane->isRemoteTab()) ? pane->currentTab().path : QString();
    enterSearchPage();
    if (m_searchPage) {
        m_searchPage->setScopePrefix(path);
    }
}

void MainWindow::showRecursiveFind()
{
    commands::PaneController *pane = activePane();
    if (!pane || !m_findTools) {
        return;
    }
    if (pane->isRemoteTab()) {
        QMessageBox::information(this, tr("递归查找"), tr("远程目录暂不支持递归查找。"));
        return;
    }
    RecursiveFindDialog dialog(m_findTools, pane->currentTab().path, this);
    connect(&dialog, &RecursiveFindDialog::openRequested, this, &MainWindow::openFromSearch);
    connect(&dialog, &RecursiveFindDialog::revealRequested, this,
            [this, &dialog](const QString &absPath) {
                dialog.reject();
                revealFromSearch(absPath);
            });
    dialog.exec();
}

void MainWindow::showDuplicateFind()
{
    commands::PaneController *pane = activePane();
    if (!pane || !m_findTools) {
        return;
    }
    if (pane->isRemoteTab()) {
        QMessageBox::information(this, tr("重复文件"), tr("远程目录暂不支持重复文件查找。"));
        return;
    }
    DuplicateFilesDialog dialog(m_findTools, pane->currentTab().path, this);
    connect(&dialog, &DuplicateFilesDialog::revealRequested, this,
            [this, &dialog](const QString &absPath) {
                dialog.reject();
                revealFromSearch(absPath);
            });
    dialog.exec();
}

void MainWindow::openFromSearch(const QString &absPath)
{
    if (absPath.isEmpty()) {
        return;
    }
    // 远程结果无法用本地应用直接打开：回到浏览页并在当前面板定位到该远程目录/文件。
    if (domain::isRemoteTabPath(absPath)) {
        commands::PaneController *pane = activePane();
        if (!pane) {
            return;
        }
        leaveSearchPage();
        if (!pane->revealPath(absPath)) {
            QMessageBox::information(this, tr("打开远程位置"),
                                     tr("无法定位到：%1").arg(absPath));
        }
        return;
    }
    if (!fileActions()) {
        return;
    }
    QString error;
    if (!fileActions()->openPath(absPath, &error) && !error.isEmpty()) {
        QMessageBox::warning(this, tr("打开失败"), error);
    }
}

void MainWindow::revealFromSearch(const QString &absPath)
{
    commands::PaneController *pane = activePane();
    if (!pane) {
        return;
    }
    leaveSearchPage();
    if (!pane->revealPath(absPath)) {
        QMessageBox::information(this, tr("打开所在位置"),
                                 tr("无法定位到：%1").arg(absPath));
    }
}

} // namespace ui
} // namespace miaolan
