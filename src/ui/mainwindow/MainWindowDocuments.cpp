#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "ui/dialogs/BurnDialog.h"
#include "ui/dialogs/CompressDialog.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QProgressDialog>

namespace miaolan {
namespace ui {

void MainWindow::populateNewMenu(QMenu *menu)
{
    if (!menu) {
        return;
    }
    menu->addAction(bindCommand(QStringLiteral("file.new_folder")));
    menu->addSeparator();
    menu->addAction(bindCommand(QStringLiteral("file.new_text")));
    menu->addAction(bindCommand(QStringLiteral("file.new_markdown")));
    menu->addAction(bindCommand(QStringLiteral("file.new_docx")));
    menu->addAction(bindCommand(QStringLiteral("file.new_xlsx")));
    menu->addAction(bindCommand(QStringLiteral("file.new_pptx")));
    menu->addSeparator();
    menu->addAction(bindCommand(QStringLiteral("file.new_file")));
}

void MainWindow::newDocumentAction(int kind)
{
    if (tryArchiveNewFile(kind)) {
        return;
    }
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions()) {
        return;
    }
    if (pane->isRemoteTab()) {
        QMessageBox::information(this, tr("新建文档"),
                                 tr("远程目录暂不支持新建文档，请先下载到本地或使用远程面板的新建文件夹。"));
        return;
    }
    if (!ensureWritableLocation()) {
        return;
    }
    const auto docKind = static_cast<commands::FileActions::NewDocKind>(kind);
    const QString defaultBase = commands::FileActions::documentDefaultName(docKind);
    const QString ext = commands::FileActions::documentExtension(docKind);
    bool accepted = false;
    QString name = QInputDialog::getText(this, defaultBase, tr("名称："), QLineEdit::Normal,
                                         defaultBase + ext, &accepted);
    if (!accepted) {
        return;
    }
    name = name.trimmed();
    if (name.isEmpty()) {
        return;
    }
    if (!name.endsWith(ext, Qt::CaseInsensitive)) {
        name += ext;
    }
    fileActions()->createDocument(pane->currentTab().path, name, docKind);
    pane->refresh();
}

void MainWindow::compressSelectionAction(const QString &format)
{
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty()) {
        return;
    }
    QProgressDialog progress(tr("正在压缩…"), tr("取消"), 0, 100, this);
    progress.setWindowTitle(tr("压缩"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.setValue(0);
    progress.show();

    const auto onProgress = [&progress](qint64 done, qint64 total, const QString &name) {
        QCoreApplication::processEvents();
        if (total > 0) {
            progress.setValue(static_cast<int>(done * 100 / total));
        }
        progress.setLabelText(tr("正在压缩：%1").arg(name));
    };
    const auto cancelled = [&progress]() {
        QCoreApplication::processEvents();
        return progress.wasCanceled();
    };
    QString output;
    QString error;
    const bool ok = commands::FileActions::compress(paths, pane->currentTab().path, format, &output,
                                                   &error, onProgress, cancelled);
    progress.close();
    if (!ok) {
        if (progress.wasCanceled()) {
            return;
        }
        QMessageBox::warning(this, tr("压缩失败"), error);
        return;
    }
    pane->refresh();
}

void MainWindow::compressDialogAction()
{
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty()) {
        return;
    }
    CompressDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    QProgressDialog progress(tr("正在压缩…"), tr("取消"), 0, 100, this);
    progress.setWindowTitle(tr("压缩"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.setValue(0);
    progress.show();

    const auto onProgress = [&progress](qint64 done, qint64 total, const QString &name) {
        QCoreApplication::processEvents();
        if (total > 0) {
            progress.setValue(static_cast<int>(done * 100 / total));
        }
        progress.setLabelText(tr("正在压缩：%1").arg(name));
    };
    const auto cancelled = [&progress]() {
        QCoreApplication::processEvents();
        return progress.wasCanceled();
    };
    QString output;
    QString error;
    const bool ok = commands::FileActions::compress(paths, pane->currentTab().path, dialog.format(),
                                                    dialog.level(), dialog.password(), &output,
                                                    &error, onProgress, cancelled);
    progress.close();
    if (!ok) {
        if (progress.wasCanceled()) {
            return;
        }
        QMessageBox::warning(this, tr("压缩失败"), error);
        return;
    }
    pane->refresh();
}

void MainWindow::burnSelectionAction()
{
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty()) {
        return;
    }
    BurnDialog dialog(paths, pane->currentTab().path, this);
    if (dialog.exec() == QDialog::Accepted) {
        pane->refresh();
    }
}

} // namespace ui
} // namespace miaolan
