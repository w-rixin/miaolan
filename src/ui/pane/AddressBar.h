#pragma once

#include <QStyle>
#include <QWidget>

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
    void commitEdit();
    void cancelEdit();

private:
    QToolButton *createButton(QStyle::StandardPixmap pixmap, const QString &tooltip);
    void rebuildCrumbs();

    QToolButton *m_backButton = nullptr;
    QToolButton *m_forwardButton = nullptr;
    QToolButton *m_upButton = nullptr;
    QToolButton *m_refreshButton = nullptr;
    QWidget *m_crumbArea = nullptr;
    QHBoxLayout *m_crumbLayout = nullptr;
    QLineEdit *m_edit = nullptr;
    QToolButton *m_favoriteButton = nullptr;
    QString m_path;
};

} // namespace ui
} // namespace miaolan
