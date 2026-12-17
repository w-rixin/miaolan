#pragma once

#include <QWidget>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSplitter;
class QPoint;

namespace miaolan {
namespace domain {
struct LanTransfer;
}
namespace commands {
class LanController;
}
namespace ui {

class LanDropZone;
class LanInboxList;

// 传输视图面板：上=在线设备，中=拖发送区，下=传输/接收箱。
// 局域网即信任边界：发现即可发，无配对、无信任审批。
class LanPane : public QWidget
{
    Q_OBJECT

public:
    explicit LanPane(QWidget *parent = nullptr);

    void setController(commands::LanController *controller);

signals:
    void notify(const QString &text);

private slots:
    void refreshPeers();
    void refreshTransfers(const domain::LanTransfer &task);
    void onSendRequested();
    void onOpenInbox();
    void onPeerDoubleClicked(QListWidgetItem *item);
    void onTransferContextMenu(const QPoint &pos);

private:
    QString selectedPeerId() const;
    domain::LanTransfer selectedTransfer() const;

    commands::LanController *m_controller = nullptr;
    QListWidget *m_peerList = nullptr;
    LanInboxList *m_transferList = nullptr;
    LanDropZone *m_dropZone = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_openInboxButton = nullptr;
};

} // namespace ui
} // namespace miaolan
