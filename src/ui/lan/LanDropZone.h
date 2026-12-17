#pragma once

#include <QFrame>
#include <QStringList>

class QDragEnterEvent;
class QDropEvent;
class QLabel;

namespace miaolan {
namespace ui {

// 传输视图的拖放靶：把文件/文件夹从另一栏文件视图拖进来，右键或点击发送。
class LanDropZone : public QFrame
{
    Q_OBJECT

public:
    explicit LanDropZone(QWidget *parent = nullptr);

    QStringList paths() const { return m_paths; }
    void clear();

signals:
    void pathsDropped(const QStringList &paths);
    void sendRequested();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void setHint(const QString &text);

    QLabel *m_hint = nullptr;
    QStringList m_paths;
};

} // namespace ui
} // namespace miaolan
