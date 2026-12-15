#pragma once

#include <QByteArray>
#include <QMainWindow>
#include <QStringList>

class QLabel;

namespace miaolan {
namespace ui {

class PaneWidget;

// 主窗口只做框架装配：菜单、工具栏、状态栏、双面板容器。
// 上限 250 行（scripts/check-source-limits.py 强制），业务逻辑不放这里。
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    void restoreWindowState(const QByteArray &geometry);
    void openLocations(const QStringList &paths);

signals:
    void windowStateChanged(const QByteArray &geometry);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void showAbout();

private:
    void buildUi();
    void buildMenus();
    void buildToolBar();
    void buildCentral();
    void buildStatusBar();

    PaneWidget *m_leftPane = nullptr;
    PaneWidget *m_rightPane = nullptr;
    QLabel *m_statusLabel = nullptr;
};

} // namespace ui
} // namespace miaolan
