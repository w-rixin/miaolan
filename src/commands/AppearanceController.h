#pragma once

#include "domain/ThemeTokens.h"

#include <QObject>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

// 外观设置门面：外观模式（跟随系统/亮色/暗色）与自定义 token 的读写与持久化。
// 只负责配置与通知；调色板/样式表应用在 ui::ThemeManager。
class AppearanceController : public QObject
{
    Q_OBJECT

public:
    explicit AppearanceController(services::SettingsStore *settings, QObject *parent = nullptr);

    domain::ThemeMode mode() const { return m_mode; }
    domain::ThemeTokens customTokens() const { return m_custom; }

    // 启动时是否恢复上次会话（标签/路径/布局），默认开启。
    bool restoreSession() const { return m_restoreSession; }
    void setRestoreSession(bool enabled);

    // 切换外观模式：值不变不重复写盘；变化时持久化并发出 themeChanged()。
    void setMode(domain::ThemeMode mode);
    // 设置自定义 token 叠层：非法颜色被丢弃（空串视为未设置）；全空等价清除自定义。
    void setCustomTokens(const domain::ThemeTokens &tokens);
    void clearCustomTokens();

signals:
    void themeChanged();

private:
    void load();
    void persist();
    void persistRestoreSession();

    services::SettingsStore *m_settings = nullptr;
    domain::ThemeMode m_mode = domain::ThemeMode::System;
    domain::ThemeTokens m_custom;
    bool m_restoreSession = true;
};

} // namespace commands
} // namespace miaolan
