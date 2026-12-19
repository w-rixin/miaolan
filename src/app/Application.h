#pragma once

#include <QApplication>
#include <QStringList>
#include <memory>

#include "platform/linux/SingleInstance.h"
#include "services/settings/SettingsStore.h"

class QTimer;

namespace miaolan {
namespace platform {
class GlobalHotkey;
}
namespace commands {
class AppearanceController;
class CommandRegistry;
class ContextMenuController;
class FileTypeController;
class FindToolsController;
class GlobalHotkeyController;
class IntegrationController;
class LayoutController;
class MetadataController;
class QuickSearchController;
class RemoteController;
class ScriptController;
class SearchPresetController;
class SendToController;
class ShortcutController;
class SyncController;
class ToolbarController;
class WorkspaceController;
}
namespace services {
class DirectoryLoader;
class Favorites;
class MetadataStore;
class OperationEngine;
class PreviewService;
class SearchService;
}
namespace ui {
class MainWindow;
class ThemeManager;
}

// 组合根：参数解析、单实例、服务与主窗口装配、会话布局持久化。跨层接线只在这里发生。
class Application : public QApplication
{
    Q_OBJECT

public:
    Application(int &argc, char **argv);
    ~Application() override;

    // 运行主循环并返回进程退出码。
    int run();

private:
    int forwardToPrimary(const QStringList &paths);
    void saveLayout();

    std::unique_ptr<services::SettingsStore> m_settings;
    std::unique_ptr<platform::SingleInstance> m_singleInstance;
    std::unique_ptr<services::DirectoryLoader> m_loader;
    std::unique_ptr<services::OperationEngine> m_engine;
    std::unique_ptr<services::PreviewService> m_preview;
    std::unique_ptr<services::SearchService> m_search;
    std::unique_ptr<services::MetadataStore> m_metadataStore;
    std::unique_ptr<commands::MetadataController> m_metadata;
    std::unique_ptr<commands::QuickSearchController> m_quickSearch;
    std::unique_ptr<commands::SearchPresetController> m_searchPresets;
    std::unique_ptr<commands::FindToolsController> m_findTools;
    std::unique_ptr<commands::AppearanceController> m_appearance;
    std::unique_ptr<ui::ThemeManager> m_theme;
    std::unique_ptr<commands::IntegrationController> m_integration;
    std::unique_ptr<commands::ShortcutController> m_shortcuts;
    std::unique_ptr<commands::ToolbarController> m_toolbarCustom;
    std::unique_ptr<commands::ContextMenuController> m_contextMenu;
    std::unique_ptr<commands::LayoutController> m_layouts;
    std::unique_ptr<commands::SendToController> m_sendTo;
    std::unique_ptr<platform::GlobalHotkey> m_hotkeyGrabber;
    std::unique_ptr<commands::GlobalHotkeyController> m_globalHotkey;
    std::unique_ptr<commands::FileTypeController> m_fileTypes;
    std::unique_ptr<commands::ScriptController> m_script;
    std::unique_ptr<commands::SyncController> m_sync;
    std::unique_ptr<commands::RemoteController> m_remote;
    std::unique_ptr<services::Favorites> m_favorites;
    std::unique_ptr<commands::CommandRegistry> m_commands;
    std::unique_ptr<commands::WorkspaceController> m_workspace;
    QTimer *m_saveTimer = nullptr;
    ui::MainWindow *m_window = nullptr;
};

} // namespace miaolan
