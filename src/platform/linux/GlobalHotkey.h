#pragma once

#include <QKeySequence>
#include <QObject>
#include <QString>

class QSocketNotifier;

namespace miaolan {
namespace platform {

// X11 全局热键抓取（xcb grab_key）：注册的组合键在任意应用中按下时发出 activated()。
// 仅 X11 桌面可用；无显示服务器、键位无效或被其他程序占用时注册失败并给出中文错误。
class GlobalHotkey : public QObject
{
    Q_OBJECT

public:
    explicit GlobalHotkey(QObject *parent = nullptr);
    ~GlobalHotkey() override;

    // 注册单个组合键（会先释放旧组合键）；失败时保持未注册状态。
    bool registerShortcut(const QKeySequence &sequence, QString *error = nullptr);
    void unregisterShortcut();
    bool isRegistered() const { return m_registered; }

signals:
    void activated();

private:
    void ensureConnection();
    void closeConnection();
    void releaseGrabs();
    void readEvents();

    void *m_connection = nullptr; // xcb_connection_t *
    void *m_symbols = nullptr;    // xcb_key_symbols_t *
    unsigned int m_root = 0;
    unsigned char m_keycode = 0;
    unsigned int m_baseMask = 0;
    unsigned int m_grabbedMasks[4] = {0, 0, 0, 0};
    int m_grabbedCount = 0;
    bool m_registered = false;
    QSocketNotifier *m_notifier = nullptr;
};

} // namespace platform
} // namespace miaolan
