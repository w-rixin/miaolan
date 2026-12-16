#include "platform/linux/GlobalHotkey.h"

#include "domain/GlobalShortcut.h"

#include <QSocketNotifier>

#include <xcb/xcb.h>
#include <xcb/xcb_keysyms.h>

#include <cstdlib>

namespace miaolan {
namespace platform {
namespace {

// 锁定键（CapsLock / NumLock）会改变实际 modifier，需要分别抓取组合。
constexpr unsigned int kLockMask = XCB_MOD_MASK_LOCK;
constexpr unsigned int kMod2Mask = XCB_MOD_MASK_2;
constexpr unsigned int kCoreModifierMask = 0xffu;

unsigned int x11ModifierMask(int qtModifiers)
{
    unsigned int mask = 0;
    if (qtModifiers & Qt::ShiftModifier) {
        mask |= XCB_MOD_MASK_SHIFT;
    }
    if (qtModifiers & Qt::ControlModifier) {
        mask |= XCB_MOD_MASK_CONTROL;
    }
    if (qtModifiers & Qt::AltModifier) {
        mask |= XCB_MOD_MASK_1;
    }
    if (qtModifiers & Qt::MetaModifier) {
        mask |= XCB_MOD_MASK_4;
    }
    return mask;
}

} // namespace

GlobalHotkey::GlobalHotkey(QObject *parent) : QObject(parent)
{
}

GlobalHotkey::~GlobalHotkey()
{
    unregisterShortcut();
    closeConnection();
}

void GlobalHotkey::ensureConnection()
{
    if (m_connection) {
        return;
    }
    int screen = 0;
    auto *connection = xcb_connect(nullptr, &screen);
    if (!connection || xcb_connection_has_error(connection)) {
        if (connection) {
            xcb_disconnect(connection);
        }
        return;
    }
    const xcb_setup_t *setup = xcb_get_setup(connection);
    if (!setup) {
        xcb_disconnect(connection);
        return;
    }
    xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
    if (!iter.data) {
        xcb_disconnect(connection);
        return;
    }
    m_connection = connection;
    m_root = static_cast<unsigned int>(iter.data->root);
    m_symbols = xcb_key_symbols_alloc(connection);
}

void GlobalHotkey::closeConnection()
{
    if (m_notifier) {
        delete m_notifier;
        m_notifier = nullptr;
    }
    if (m_symbols) {
        xcb_key_symbols_free(static_cast<xcb_key_symbols_t *>(m_symbols));
        m_symbols = nullptr;
    }
    if (m_connection) {
        xcb_disconnect(static_cast<xcb_connection_t *>(m_connection));
        m_connection = nullptr;
    }
    m_root = 0;
}

void GlobalHotkey::releaseGrabs()
{
    if (!m_connection || m_grabbedCount == 0) {
        m_grabbedCount = 0;
        return;
    }
    auto *connection = static_cast<xcb_connection_t *>(m_connection);
    for (int i = 0; i < m_grabbedCount; ++i) {
        xcb_ungrab_key(connection, static_cast<xcb_keycode_t>(m_keycode),
                       static_cast<xcb_window_t>(m_root),
                       static_cast<uint16_t>(m_grabbedMasks[i]));
    }
    m_grabbedCount = 0;
    xcb_flush(connection);
}

void GlobalHotkey::unregisterShortcut()
{
    releaseGrabs();
    m_registered = false;
    m_keycode = 0;
    m_baseMask = 0;
    if (m_notifier) {
        m_notifier->setEnabled(false);
    }
}

bool GlobalHotkey::registerShortcut(const QKeySequence &sequence, QString *error)
{
    unregisterShortcut();
    const domain::GlobalShortcut parsed = domain::parseGlobalShortcut(sequence);
    if (!parsed.valid) {
        if (error) {
            *error = domain::globalShortcutErrorText(parsed.error);
        }
        return false;
    }

    ensureConnection();
    if (!m_connection || !m_symbols) {
        if (error) {
            *error = QStringLiteral("无法连接到 X11 显示服务器（全局热键仅在 X11 桌面可用）");
        }
        closeConnection();
        return false;
    }

    auto *connection = static_cast<xcb_connection_t *>(m_connection);
    auto *symbols = static_cast<xcb_key_symbols_t *>(m_symbols);
    xcb_keycode_t *codes =
        xcb_key_symbols_get_keycode(symbols, static_cast<xcb_keysym_t>(parsed.keySym));
    unsigned char keycode = 0;
    if (codes) {
        if (codes[0]) {
            keycode = static_cast<unsigned char>(codes[0]);
        }
        free(codes);
    }
    if (!keycode) {
        if (error) {
            *error = QStringLiteral("当前键盘布局无法产生该按键");
        }
        return false;
    }

    const unsigned int base = x11ModifierMask(parsed.modifiers);
    const unsigned int extras[4] = {0u, kLockMask, kMod2Mask, kLockMask | kMod2Mask};
    for (unsigned int extra : extras) {
        const uint16_t modifier = static_cast<uint16_t>(base | extra);
        const xcb_void_cookie_t cookie =
            xcb_grab_key_checked(connection, 0, static_cast<xcb_window_t>(m_root), modifier,
                                 static_cast<xcb_keycode_t>(keycode), XCB_GRAB_MODE_ASYNC,
                                 XCB_GRAB_MODE_ASYNC);
        xcb_generic_error_t *grabError = xcb_request_check(connection, cookie);
        if (grabError) {
            free(grabError);
            for (int i = 0; i < m_grabbedCount; ++i) {
                xcb_ungrab_key(connection, static_cast<xcb_keycode_t>(keycode),
                               static_cast<xcb_window_t>(m_root),
                               static_cast<uint16_t>(m_grabbedMasks[i]));
            }
            m_grabbedCount = 0;
            xcb_flush(connection);
            if (error) {
                *error = QStringLiteral("全局热键已被其他程序占用");
            }
            return false;
        }
        m_grabbedMasks[m_grabbedCount++] = modifier;
    }

    // 只订阅当前连接在 root 上的按键事件（每个客户端的事件掩码相互独立）。
    const uint32_t eventMask = XCB_EVENT_MASK_KEY_PRESS;
    xcb_change_window_attributes(connection, static_cast<xcb_window_t>(m_root),
                                 XCB_CW_EVENT_MASK, &eventMask);
    xcb_flush(connection);

    m_keycode = keycode;
    m_baseMask = base;
    m_registered = true;
    if (!m_notifier) {
        m_notifier = new QSocketNotifier(xcb_get_file_descriptor(connection),
                                         QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, [this](int) { readEvents(); });
    }
    m_notifier->setEnabled(true);
    return true;
}

void GlobalHotkey::readEvents()
{
    auto *connection = static_cast<xcb_connection_t *>(m_connection);
    if (!connection) {
        return;
    }
    while (xcb_generic_event_t *event = xcb_poll_for_event(connection)) {
        const uint8_t type = static_cast<uint8_t>(event->response_type & 0x7f);
        if (type == XCB_KEY_PRESS && m_registered) {
            auto *press = reinterpret_cast<xcb_key_press_event_t *>(event);
            const unsigned int state = static_cast<unsigned int>(press->state) & kCoreModifierMask;
            const unsigned int effective = state & ~(kLockMask | kMod2Mask);
            if (press->detail == m_keycode && effective == m_baseMask) {
                emit activated();
            }
        }
        free(event);
    }
    xcb_flush(connection);
}

} // namespace platform
} // namespace miaolan
