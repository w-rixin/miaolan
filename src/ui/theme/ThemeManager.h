#pragma once

#include "domain/ThemeTokens.h"

#include <QFont>
#include <QObject>
#include <QPalette>
#include <QString>

namespace miaolan {
namespace commands {
class AppearanceController;
}

namespace ui {

// 主题应用器：把语义 token 转成 QPalette + 全局 QSS 并应用到 QApplication。
// 「跟随系统」且无自定义 token 时恢复启动时的系统原生调色板/样式，保留 UKUI 原生观感。
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    explicit ThemeManager(commands::AppearanceController *appearance, QObject *parent = nullptr);

    // 按当前外观设置应用主题（启动时与外观设置变化时调用）。
    void applyCurrent();
    // 应用界面字号到 QApplication 全局字体（0 表示恢复启动时系统字体）。
    void applyUiFont();

    bool isDarkActive() const { return m_darkActive; }
    domain::ThemeTokens currentTokens() const { return m_tokens; }

    // 系统当前是否为暗色（以 QApplication 当前调色板窗口底色亮度判断）。
    static bool systemPrefersDark();
    // 依据模式、系统亮暗与自定义叠层解析出最终 token。
    static domain::ThemeTokens resolveTokens(domain::ThemeMode mode, bool systemDark,
                                             const domain::ThemeTokens &custom);
    static QPalette buildPalette(const domain::ThemeTokens &tokens);
    static QString buildStyleSheet(const domain::ThemeTokens &tokens);

private:
    void apply(domain::ThemeMode mode, const domain::ThemeTokens &custom);

    commands::AppearanceController *m_appearance = nullptr;
    QPalette m_originalPalette;
    QFont m_originalFont;
    QString m_originalStyleSheet;
    domain::ThemeTokens m_tokens;
    bool m_darkActive = false;
};

} // namespace ui
} // namespace miaolan
