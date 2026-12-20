#include "ui/theme/ThemeManager.h"

#include "commands/AppearanceController.h"

#include <QApplication>
#include <QColor>
#include <QStyle>

namespace miaolan {
namespace ui {

ThemeManager::ThemeManager(commands::AppearanceController *appearance, QObject *parent)
    : QObject(parent), m_appearance(appearance)
{
    if (qApp) {
        m_originalPalette = qApp->palette();
        m_originalFont = qApp->font();
        m_originalStyleSheet = qApp->styleSheet();
    }
    if (m_appearance) {
        connect(m_appearance, &commands::AppearanceController::themeChanged, this,
                &ThemeManager::applyCurrent);
        connect(m_appearance, &commands::AppearanceController::uiFontChanged, this,
                &ThemeManager::applyUiFont);
    }
}

bool ThemeManager::systemPrefersDark()
{
    if (!qApp) {
        return false;
    }
    return qApp->palette().color(QPalette::Window).lightness() < 128;
}

domain::ThemeTokens ThemeManager::resolveTokens(domain::ThemeMode mode, bool systemDark,
                                                const domain::ThemeTokens &custom)
{
    const bool dark = mode == domain::ThemeMode::Dark
                      || (mode == domain::ThemeMode::System && systemDark);
    const domain::ThemeTokens base =
        dark ? domain::ThemeTokens::dark() : domain::ThemeTokens::light();
    return domain::ThemeTokens::merged(base, custom);
}

QPalette ThemeManager::buildPalette(const domain::ThemeTokens &tokens)
{
    const domain::ThemeTokens t = domain::ThemeTokens::merged(domain::ThemeTokens::light(), tokens);
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(t.bgWindow));
    palette.setColor(QPalette::WindowText, QColor(t.fgPrimary));
    palette.setColor(QPalette::Base, QColor(t.bgSurface));
    palette.setColor(QPalette::AlternateBase, QColor(t.rowAlt));
    palette.setColor(QPalette::Text, QColor(t.fgPrimary));
    palette.setColor(QPalette::Button, QColor(t.bgWindow));
    palette.setColor(QPalette::ButtonText, QColor(t.fgPrimary));
    palette.setColor(QPalette::Highlight, QColor(t.bgSelected));
    palette.setColor(QPalette::HighlightedText, QColor(t.fgPrimary));
    palette.setColor(QPalette::ToolTipBase, QColor(t.bgSurface));
    palette.setColor(QPalette::ToolTipText, QColor(t.fgPrimary));
    palette.setColor(QPalette::Link, QColor(t.accent));
    palette.setColor(QPalette::LinkVisited, QColor(t.accent));
    palette.setColor(QPalette::Mid, QColor(t.border));
    palette.setColor(QPalette::Dark, QColor(t.border));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(t.fgMuted));
    palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(t.fgMuted));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(t.fgMuted));
    return palette;
}

QString ThemeManager::buildStyleSheet(const domain::ThemeTokens &tokens)
{
    const domain::ThemeTokens t = domain::ThemeTokens::merged(domain::ThemeTokens::light(), tokens);
    QString qss = QStringLiteral(
        "QMainWindow, QDialog { background-color: {bgWindow}; color: {fgPrimary}; }\n"
        "QMenu { padding: 6px 2px; }\n"
        "QMenuBar, QMenu, QToolBar, QStatusBar { background-color: {bgWindow}; color: {fgPrimary}; }\n"
        "QMenuBar::item { padding: 0px 8px; background: transparent; }\n"
        "QToolButton#flatMenuButton { background: transparent; border: none; padding: 0px 9px; color: {fgPrimary}; }\n"
        "QToolButton#flatMenuButton:hover, QToolButton#flatMenuButton:pressed, QToolButton#flatMenuButton:open { background-color: {bgSelected}; }\n"
        "QToolButton#menuBarCornerButton { background: transparent; border: 1px solid transparent; border-radius: 3px; padding: 2px 8px; color: {fgPrimary}; }\n"
        "QToolButton#menuBarCornerButton:hover { background-color: {bgSelected}; }\n"
        "QToolButton#menuBarCornerButton:checked { background-color: {bgSelected}; border-color: {accent}; }\n"
        "QMenuBar::item:selected, QMenu::item:selected { background-color: {bgSelected}; color: {fgPrimary}; }\n"
        "QMenu::item { padding: 4px 20px 4px 10px; color: {fgPrimary}; }\n"
        "QMenu::item:disabled { color: {fgMuted}; }\n"
        "QMenu::separator { height: 1px; background: {border}; margin: 4px 8px; }\n"
        "QToolBar { border-bottom: 1px solid {border}; spacing: 2px; padding: 2px; }\n"
        "QToolBar QToolButton { background: transparent; border: 1px solid transparent; padding: 2px 6px; border-radius: 3px; }\n"
        "QToolBar QToolButton:hover { background-color: {bgSelected}; border-color: {border}; }\n"
        "QToolBar QToolButton:checked { background-color: {bgSelected}; border-color: {accent}; }\n"
        "QStatusBar::item { border: none; }\n"
        "QLineEdit, QComboBox, QSpinBox, QPlainTextEdit, QTextEdit { background-color: {bgSurface}; color: {fgPrimary}; border: 1px solid {border}; border-radius: 2px; padding: 2px 4px; selection-background-color: {bgSelected}; selection-color: {fgPrimary}; }\n"
        "QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QPlainTextEdit:focus, QTextEdit:focus { border-color: {accent}; }\n"
        "QTableView, QTreeView, QListView, QTreeWidget, QTableWidget { background-color: {bgSurface}; alternate-background-color: {rowAlt}; color: {fgPrimary}; border: 1px solid {border}; selection-background-color: {bgSelected}; selection-color: {fgPrimary}; }\n"
        "QHeaderView { background-color: {bgWindow}; }\n"
        "QHeaderView::section { background-color: {bgWindow}; color: {fgMuted}; border: none; border-right: 1px solid {border}; border-bottom: 1px solid {border}; padding: 3px 6px; }\n"
        "QPushButton { background-color: {bgSurface}; color: {fgPrimary}; border: 1px solid {border}; border-radius: 2px; padding: 4px 12px; }\n"
        "QPushButton:hover { background-color: {bgSelected}; }\n"
        "QPushButton:pressed { background-color: {border}; }\n"
        "QPushButton:disabled { color: {fgMuted}; }\n"
        "QTabBar::tab { background-color: {bgWindow}; color: {fgMuted}; border: 1px solid {border}; padding: 2px 10px; min-height: 22px; }\n"
        "QTabBar::tab:selected { background-color: {bgSurface}; color: {fgPrimary}; }\n"
        "QToolTip { background-color: {bgSurface}; color: {fgPrimary}; border: 1px solid {border}; padding: 3px 6px; }\n"
        "QGroupBox { border: 1px solid {border}; border-radius: 2px; margin-top: 8px; padding-top: 6px; }\n"
        "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; color: {fgMuted}; }\n"
        "QScrollBar:vertical, QScrollBar:horizontal { background: {bgWindow}; }\n"
        "QScrollBar::handle:vertical, QScrollBar::handle:horizontal { background: {border}; border-radius: 3px; min-height: 24px; min-width: 24px; }\n"
        "QScrollBar::add-line, QScrollBar::sub-line { width: 0px; height: 0px; }\n"
        "QSplitter::handle { background: {border}; }\n"
        "QCheckBox, QRadioButton, QLabel { color: {fgPrimary}; background: transparent; }\n");
    auto put = [&qss](const char *name, const QString &value) {
        qss.replace(QString::fromLatin1(name), value);
    };
    put("{bgWindow}", t.bgWindow);
    put("{bgSurface}", t.bgSurface);
    put("{bgSelected}", t.bgSelected);
    put("{fgPrimary}", t.fgPrimary);
    put("{fgMuted}", t.fgMuted);
    put("{accent}", t.accent);
    put("{border}", t.border);
    put("{rowAlt}", t.rowAlt);
    return qss;
}

void ThemeManager::applyUiFont()
{
    if (!qApp) {
        return;
    }
    QFont font = m_originalFont;
    const int pointSize = m_appearance ? m_appearance->uiFontPointSize() : 0;
    if (pointSize > 0) {
        font.setPointSize(pointSize);
    }
    qApp->setFont(font);
}

void ThemeManager::applyCurrent()
{
    if (!qApp) {
        return;
    }
    applyUiFont();
    const domain::ThemeMode mode =
        m_appearance ? m_appearance->mode() : domain::ThemeMode::System;
    const domain::ThemeTokens custom =
        m_appearance ? m_appearance->customTokens() : domain::ThemeTokens();
    apply(mode, custom);
}

void ThemeManager::apply(domain::ThemeMode mode, const domain::ThemeTokens &custom)
{
    // 用启动时保存的原始系统调色板判断系统亮暗，避免被自身上一次应用的主题干扰。
    const bool systemDark = m_originalPalette.color(QPalette::Window).lightness() < 128;
    if (mode == domain::ThemeMode::System && custom.isEmpty()) {
        m_darkActive = systemDark;
        m_tokens = systemDark ? domain::ThemeTokens::dark() : domain::ThemeTokens::light();
        qApp->setStyleSheet(m_originalStyleSheet);
        qApp->setPalette(m_originalPalette);
        return;
    }
    const domain::ThemeTokens tokens = resolveTokens(mode, systemDark, custom);
    m_darkActive = mode == domain::ThemeMode::Dark
                   || (mode == domain::ThemeMode::System && systemDark);
    m_tokens = tokens;
    qApp->setPalette(buildPalette(tokens));
    qApp->setStyleSheet(buildStyleSheet(tokens));
}

} // namespace ui
} // namespace miaolan
