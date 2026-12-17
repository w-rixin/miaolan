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
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override;
    Qt::DropActions supportedDragActions() const override;
};

} // namespace ui
} // namespace miaolan
