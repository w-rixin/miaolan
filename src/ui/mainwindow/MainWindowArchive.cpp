#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "commands/FileTypeController.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/FileEntry.h"
#include "infra/PathUtils.h"
#include "ui/pane/PaneWidget.h"

#include <QMessageBox>
#include <QStringList>

namespace miaolan {
namespace ui {

void MainWindow::openSelection()
{
    commands::PaneController *pane = activePane();
    if (pane && pane->isRemoteTab()) {
        if (PaneWidget *widget = activePaneWidget()) {
            widget->openRemoteSelection();
        }
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    if (paths.size() == 1) {
        const QString &first = paths.first();
        if (commands::FileActions::isArchivePseudoPath(first)) {
            if (fileActions()->isArchiveDirectory(first)) {
                if (pane) {
                    pane->openPath(first);
                }
                return;
            }
            QString error;
            if (!fileActions()->openPath(first, &error) && !error.isEmpty()) {
                QMessageBox::information(this, tr("打开"), error);
            }
            return;
        }
        const domain::EntryProperties props = commands::FileActions::inspect(first);
        if (props.isDir) {
            if (pane) {
                pane->openPath(first);
            }
            return;
        }
        // 本地压缩包：进入内置只读浏览（伪路径），而非交给外部归档工具。
        if (commands::FileActions::isArchiveFilePath(first)) {
            if (pane) {
                pane->openPath(first);
            }
            return;
        }
    }
    for (const QString &item : paths) {
        const domain::EntryProperties props = commands::FileActions::inspect(item);
        if (props.isDir) {
            continue;
        }
        if (m_fileTypes) {
            bool handled = false;
            QString customError;
            const bool started = m_fileTypes->openCustom(item, &handled, &customError);
            if (handled) {
                if (!started) {
                    QMessageBox::warning(this, tr("打开失败"),
                                         customError.isEmpty() ? tr("无法启动外部程序")
                                                               : customError);
                }
                continue;
            }
        }
        QString error;
        if (!fileActions()->openPath(item, &error) && !error.isEmpty()) {
            QMessageBox::warning(this, tr("打开失败"), error);
        }
    }
}

void MainWindow::extractArchiveAction(bool intoFolder)
{
    const QStringList selected = selectedPathsOrWarn();
    if (selected.isEmpty() || !fileActions()) {
        return;
    }
    QStringList archives;
    for (const QString &item : selected) {
        if (commands::FileActions::isArchiveFilePath(item)) {
            archives.append(item);
        }
    }
    if (archives.isEmpty()) {
        QMessageBox::information(this, tr("解压"),
                                 tr("请选择压缩包文件（zip、7z、tar、gz 等）。"));
        return;
    }
    if (archives.size() > 1) {
        QMessageBox::information(this, tr("解压"), tr("一次只能解压一个压缩包。"));
        return;
    }
    commands::PaneController *pane = activePane();
    if (!pane) {
        return;
    }
    QString destDir = pane->currentTab().path;
    if (commands::FileActions::isArchivePseudoPath(destDir)) {
        destDir = commands::FileActions::archiveParentDir(destDir);
    }
    if (destDir.isEmpty()) {
        return;
    }
    const QString archive = archives.first();
    if (!intoFolder) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, tr("解压到此处"),
            tr("将把“%1”解压到当前文件夹。\n同名文件会被覆盖，是否继续？")
                .arg(path::displayName(archive)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }
    }
    const QString subfolder =
        intoFolder ? commands::FileActions::archiveFolderName(archive) : QString();
    fileActions()->extractArchive(archive, destDir, subfolder);
}

} // namespace ui
} // namespace miaolan
