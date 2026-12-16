#pragma once

#include <QDialog>
#include <QList>
#include <QString>

class QListWidget;

namespace miaolan {
namespace ui {

// 「打开方式」对话框：列出系统 .desktop 应用（支持文件参数），双击或确定启动。
class OpenWithDialog : public QDialog
{
    Q_OBJECT

public:
    struct AppItem {
        QString name;
        QString exec;
        QString note; // 「系统默认」/「系统推荐」，空表示其他应用
    };

    explicit OpenWithDialog(const QList<AppItem> &apps, QWidget *parent = nullptr);
    AppItem selectedApp() const;

private:
    QList<AppItem> m_apps;
    QListWidget *m_list = nullptr;
};

} // namespace ui
} // namespace miaolan
