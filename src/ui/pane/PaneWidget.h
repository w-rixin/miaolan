#pragma once

#include <QWidget>

class QLabel;

namespace miaolan {
namespace ui {

// 单侧面板：M0 只显示占位与当前路径；文件视图在 M1 接入。
class PaneWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PaneWidget(QWidget *parent = nullptr);

    // 更新面板顶部显示的路径文本（M0 仅展示）。
    void setLocationText(const QString &text);

private:
    QLabel *m_locationLabel = nullptr;
    QLabel *m_placeholder = nullptr;
};

} // namespace ui
} // namespace miaolan
