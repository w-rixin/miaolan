#pragma once

#include <QListWidget>

class QMimeData;

namespace miaolan {
namespace ui {

// 传输/接收条目列表：已完成的接收条目可被拖出，作为本地文件 URL 放入另一栏文件视图归档。
// 路径以 Qt::UserRole + 1 存放在条目上（发送条目无本地落盘路径，不可拖出）。
class LanInboxList : public QListWidget
{
    Q_OBJECT

public:
    explicit LanInboxList(QWidget *parent = nullptr);

protected:
    // Qt 5.12 下 QListWidget::mimeData(items) 非虚函数，改从虚函数 startDrag 构造拖放数据。
    void startDrag(Qt::DropActions supportedActions) override;
};

} // namespace ui
} // namespace miaolan
