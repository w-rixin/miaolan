#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/LayoutController.h"
#include "commands/WorkspaceController.h"
#include "ui/dialogs/LayoutManagerDialog.h"

#include <QAction>
#include <QGuiApplication>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QScreen>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSplitter>

namespace miaolan {
namespace ui {

void MainWindow::registerLayoutMenu(QMenu *viewMenu)
{
    if (!viewMenu || !m_layouts) {
        return;
    }
    m_layoutMenu = viewMenu->addMenu(tr("布局(&L)"));
    m_layoutMenu->setToolTip(tr("另存、切换命名窗口布局"));
    connect(m_layoutMenu, &QMenu::aboutToShow, this, &MainWindow::syncLayoutMenu);
    syncLayoutMenu();
}

void MainWindow::syncLayoutMenu()
{
    if (!m_layoutMenu || !m_layouts) {
        return;
    }
    m_layoutMenu->clear();
    const QStringList names = m_layouts->names();
    if (names.isEmpty()) {
        QAction *empty = m_layoutMenu->addAction(tr("（暂无保存的布局）"));
        empty->setEnabled(false);
    } else {
        for (const QString &name : names) {
            QAction *action = m_layoutMenu->addAction(name);
            connect(action, &QAction::triggered, this, [this, name]() { applyLayoutByName(name); });
        }
    }
    m_layoutMenu->addSeparator();
    m_layoutMenu->addAction(bindCommand(QStringLiteral("layout.save")));
    m_layoutMenu->addAction(bindCommand(QStringLiteral("layout.manage")));
}

void MainWindow::saveLayoutPrompt()
{
    if (!m_layouts) {
        return;
    }
    bool ok = false;
    const QString input = QInputDialog::getText(this, tr("另存当前布局"), tr("布局名称："),
                                                QLineEdit::Normal, QString(), &ok);
    if (!ok) {
        return;
    }
    const QString name = commands::LayoutController::normalizeName(input);
    if (name.isEmpty()) {
        QMessageBox::warning(
            this, tr("另存当前布局"),
            tr("布局名称不能为空，且不超过 %1 个字符")
                .arg(commands::LayoutController::kMaxNameLength));
        return;
    }
    const bool exists = m_layouts->contains(name);
    if (exists) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, tr("另存当前布局"), tr("已存在同名布局「%1」，是否覆盖？").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }
    }
    QString error;
    if (!m_layouts->saveCurrent(name, exists, &error)) {
        QMessageBox::warning(this, tr("另存当前布局失败"),
                             error.isEmpty() ? tr("无法保存布局") : error);
        return;
    }
    if (m_statusLabel) {
        m_statusLabel->setText(tr("已保存布局：%1").arg(name));
    }
}

void MainWindow::applyLayoutByName(const QString &name)
{
    if (!m_layouts) {
        return;
    }
    QString error;
    if (!m_layouts->apply(name, &error)) {
        QMessageBox::warning(this, tr("切换布局失败"), error);
        return;
    }
    leaveSearchPage();
    if (m_statusLabel) {
        m_statusLabel->setText(tr("已切换到布局：%1").arg(name));
    }
}

void MainWindow::openLayoutManager()
{
    if (!m_layouts) {
        return;
    }
    LayoutManagerDialog dialog(m_layouts, this);
    dialog.exec();
}

void MainWindow::onLayoutApplied()
{
    if (!m_workspace) {
        return;
    }
    if (m_paneSplitter) {
        const QList<int> sizes = m_workspace->splitterSizes();
        if (sizes.size() == 2) {
            const QSignalBlocker blocker(m_paneSplitter);
            m_paneSplitter->setSizes(sizes);
        }
    }
    syncCommandStates();
    onActivePaneChanged(m_workspace->activePane());
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    if (isMaximized() || isFullScreen()) {
        return;
    }
    QScreen *screen = QGuiApplication::screenAt(frameGeometry().center());
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (!screen) {
        return;
    }
    const QRect avail = screen->availableGeometry();
    QRect g = geometry();
    if (g.width() > avail.width()) {
        g.setWidth(avail.width());
    }
    if (g.height() > avail.height()) {
        g.setHeight(avail.height());
    }
    g.moveLeft(qBound(avail.left(), g.left(), avail.right() - g.width()));
    g.moveTop(qBound(avail.top(), g.top(), avail.bottom() - g.height()));
    if (g != geometry()) {
        setGeometry(g);
    }
}

} // namespace ui
} // namespace miaolan
