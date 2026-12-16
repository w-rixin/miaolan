#pragma once

#include <QStringList>
#include <QWidget>

class QCompleter;
class QHBoxLayout;
class QLineEdit;
class QToolButton;

namespace miaolan {
namespace ui {

// 地址栏：后退/前进/上一级/刷新 + 面包屑路径（双击空白处或 Ctrl+L 切换为可编辑路径）+ 收藏星标。
class AddressBar : public QWidget
{
    Q_OBJECT

public:
    explicit AddressBar(QWidget *parent = nullptr);

    void setPath(const QString &path);
    void setNavigationState(bool canBack, bool canForward, bool canUp);
    void setFavorite(bool favorite);
    // 远程目录不提供本地收藏，隐藏星标。
    void setFavoriteVisible(bool visible);
    // 在地址栏右侧追加内嵌控件（快速过滤框、类型选择框）。
    void addTrailingWidget(QWidget *widget);
    // 最近访问地址（最多 10 条），点击下拉按钮选择。
    void setRecentPaths(const QStringList &paths);
    // 后退/前进历史路径（供按钮右键下拉快速跳转）。
    void setHistoryPaths(const QStringList &back, const QStringList &forward);
    // 编辑态路径补全候选（历史路径 + 当前目录直接子目录的绝对路径）。
    void setCompletionPaths(const QStringList &paths);

signals:
    void backRequested();
    void forwardRequested();
    void upRequested();
    void refreshRequested();
    void pathSubmitted(const QString &path);
    void favoriteToggled();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void beginEdit();
    void showRecentMenu();
    void showBackHistoryMenu();
    void showForwardHistoryMenu();
    void commitEdit();
    void cancelEdit();

private:
    QToolButton *createButton(const QString &iconPath, const QString &tooltip);
    void rebuildCrumbs();
    void showHistoryMenu(QToolButton *button, const QStringList &history);
    void setupCompleter();

    QHBoxLayout *m_rootLayout = nullptr;
    QToolButton *m_backButton = nullptr;
    QToolButton *m_forwardButton = nullptr;
    QToolButton *m_upButton = nullptr;
    QToolButton *m_refreshButton = nullptr;
    QToolButton *m_recentButton = nullptr;
    QWidget *m_crumbArea = nullptr;
    QHBoxLayout *m_crumbLayout = nullptr;
    QLineEdit *m_edit = nullptr;
    QCompleter *m_completer = nullptr;
    QToolButton *m_favoriteButton = nullptr;
    QString m_path;
    QStringList m_recentPaths;
    QStringList m_backPaths;
    QStringList m_forwardPaths;
};

} // namespace ui
} // namespace miaolan
