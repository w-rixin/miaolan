#include "app/Application.h"

#include "commands/AppearanceController.h"
#include "commands/CommandRegistry.h"
#include "commands/ContextMenuController.h"
#include "commands/FileTypeController.h"
#include "commands/FindToolsController.h"
#include "commands/GlobalHotkeyController.h"
#include "commands/IntegrationController.h"
#include "commands/LayoutController.h"
#include "commands/MetadataController.h"
#include "commands/QuickSearchController.h"
#include "commands/RemoteController.h"
#include "commands/ScriptController.h"
#include "commands/SearchPresetController.h"
#include "commands/SendToController.h"
#include "commands/SyncController.h"
#include "commands/ShortcutController.h"
#include "commands/ToolbarController.h"
#include "commands/WorkspaceController.h"
#include "domain/LayoutConfig.h"
#include "infra/Logger.h"
#include "platform/linux/GlobalHotkey.h"
#include "services/browse/Favorites.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/filesystem/DirectoryLoader.h"
#include "services/metadata/MetadataStore.h"
#include "services/operations/OperationEngine.h"
#include "services/preview/PreviewService.h"
#include "services/preview/ThumbnailProvider.h"
#include "services/search/SearchService.h"
#include "ui/fileview/IconProvider.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/theme/ThemeManager.h"

#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QJsonObject>
#include <QJsonValue>
#include <QStandardPaths>
#include <QTimer>

namespace miaolan {

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
    setApplicationDisplayName(QStringLiteral("秒览"));
    setQuitOnLastWindowClosed(true);
    services::ArchiveReader::ensureUtf8Locale();
}

// 析构放在这里：此时各服务类型均已是完整类型，unique_ptr 才能正确析构。
Application::~Application() = default;

int Application::run()
{
    logging::install();

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("秒览 - 银河麒麟双栏文件管理器"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("paths"),
                                 QStringLiteral("启动时打开的路径（可选）"),
                                 QStringLiteral("[paths...]"));
    parser.process(*this);

    const QStringList paths = parser.positionalArguments();

    m_singleInstance = std::make_unique<platform::SingleInstance>();
    QString listenError;
    if (!m_singleInstance->tryListen(&listenError)) {
        return forwardToPrimary(paths);
    }
    connect(m_singleInstance.get(), &platform::SingleInstance::argumentsReceived, this,
            [this](const QStringList &args) {
                if (m_window) {
                    m_window->openLocations(args);
                    m_window->showNormal();
                    m_window->raise();
                    m_window->activateWindow();
                }
            });

    m_settings = std::make_unique<services::SettingsStore>();
    QString settingsError;
    if (!m_settings->open(&settingsError)) {
        qWarning().noquote() << QStringLiteral("配置初始化失败：%1").arg(settingsError);
    }

    // 注入缩略图回调：UI 层不直接依赖 services，组合根在此桥接。
    ui::setThumbnailFetcher([](const QString &sourcePath, int side) {
        return services::ThumbnailProvider::thumbnail(sourcePath, side);
    });

    // 主题须在窗口创建前应用：各面板构造时按当前调色板取色。
    m_appearance = std::make_unique<commands::AppearanceController>(m_settings.get());
    m_theme = std::make_unique<ui::ThemeManager>(m_appearance.get());
    m_theme->applyCurrent();
    m_integration = std::make_unique<commands::IntegrationController>(m_settings.get());

    domain::LayoutConfig restored;
    // 会话恢复开关关闭时不载入上次的标签/路径/分栏，仅恢复默认布局（窗口几何仍单独恢复）。
    if (m_appearance->restoreSession()) {
        const QJsonValue layoutValue = m_settings->value(QStringLiteral("layout"));
        if (layoutValue.isObject()) {
            restored = domain::LayoutConfig::fromJson(layoutValue.toObject());
        }
    }
    if (!restored.hasPaneLayout()) {
        restored = domain::LayoutConfig();
    }

    m_favorites = std::make_unique<services::Favorites>(
        m_settings->configDir() + QStringLiteral("/favorites.json"));
    QString favoritesError;
    if (!m_favorites->load(&favoritesError)) {
        qWarning().noquote() << QStringLiteral("读取收藏失败：%1").arg(favoritesError);
    }

    m_loader = std::make_unique<services::DirectoryLoader>();
    m_engine = std::make_unique<services::OperationEngine>();
    m_preview = std::make_unique<services::PreviewService>();
    m_commands = std::make_unique<commands::CommandRegistry>();
    m_remote = std::make_unique<commands::RemoteController>(m_settings.get());
    m_remote->load();
    m_workspace = std::make_unique<commands::WorkspaceController>(
        m_loader.get(), m_favorites.get(), m_engine.get(), m_preview.get(), restored,
        m_remote.get());
    m_workspace->registerCommands(m_commands.get());
    m_workspace->registerExtraCommands(m_commands.get());
    m_shortcuts = std::make_unique<commands::ShortcutController>(m_commands.get(), m_settings.get());
    m_toolbarCustom =
        std::make_unique<commands::ToolbarController>(m_commands.get(), m_settings.get());
    m_contextMenu =
        std::make_unique<commands::ContextMenuController>(m_commands.get(), m_settings.get());
    m_workspace->setContextMenuController(m_contextMenu.get());
    m_layouts = std::make_unique<commands::LayoutController>(m_workspace.get(), m_settings.get());
    m_sendTo = std::make_unique<commands::SendToController>(m_settings.get());
    m_sendTo->load();
    m_hotkeyGrabber = std::make_unique<platform::GlobalHotkey>();
    m_globalHotkey = std::make_unique<commands::GlobalHotkeyController>(m_hotkeyGrabber.get(),
                                                                        m_settings.get());
    // 文件类型规则须在窗口创建前载入：列表图标/颜色/类型列读取进程内生效规则。
    m_fileTypes = std::make_unique<commands::FileTypeController>(m_settings.get());
    m_fileTypes->load();
    m_script =
        std::make_unique<commands::ScriptController>(m_commands.get(), m_workspace.get());
    m_sync = std::make_unique<commands::SyncController>(m_engine.get());

    QString dataBase = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataBase.isEmpty()) {
        dataBase = QDir::homePath() + QStringLiteral("/.local/share/miaolan");
    }
    m_search = std::make_unique<services::SearchService>(dataBase);
    m_quickSearch = std::make_unique<commands::QuickSearchController>(
        m_search.get(), m_preview.get(), m_settings.get(), m_remote.get());
    m_searchPresets = std::make_unique<commands::SearchPresetController>(m_settings.get());
    m_searchPresets->load();
    m_findTools = std::make_unique<commands::FindToolsController>();

    m_metadataStore =
        std::make_unique<services::MetadataStore>(dataBase + QStringLiteral("/metadata.db"));
    m_metadata = std::make_unique<commands::MetadataController>(m_metadataStore.get());
    QString metadataError;
    if (m_metadataStore->open(&metadataError)) {
        if (!m_metadata->load(&metadataError)) {
            qWarning().noquote() << QStringLiteral("读取标注元数据失败：%1").arg(metadataError);
        }
    } else {
        qWarning().noquote() << QStringLiteral("打开标注元数据库失败：%1").arg(metadataError);
    }
    m_workspace->setMetadataController(m_metadata.get());

    m_window = new ui::MainWindow(m_workspace.get(), m_commands.get(), m_quickSearch.get(),
                                  m_searchPresets.get(), m_findTools.get(),
                                  m_appearance.get(), m_integration.get(),
                                  m_shortcuts.get(), m_toolbarCustom.get(), m_layouts.get(),
                                  m_sendTo.get(), m_globalHotkey.get(), m_fileTypes.get(),
                                  m_script.get(), m_sync.get(), m_remote.get());
    // 快捷键/工具栏/右键覆盖须在主窗口注册完全部命令后载入：命令表补齐后校验才完整。
    m_toolbarCustom->load();
    m_contextMenu->load();
    m_shortcuts->load();
    m_layouts->load();
    m_globalHotkey->load();
    connect(m_globalHotkey.get(), &commands::GlobalHotkeyController::activated, this, [this]() {
        if (m_window) {
            m_window->bringToFront();
        }
    });
    if (!restored.windowGeometry.isEmpty()) {
        m_window->restoreWindowState(
            QByteArray::fromBase64(restored.windowGeometry.toLatin1()));
    }

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(500);
    connect(m_saveTimer, &QTimer::timeout, this, [this]() { saveLayout(); });
    connect(m_workspace.get(), &commands::WorkspaceController::layoutChanged, this, [this]() {
        if (m_saveTimer) {
            m_saveTimer->start();
        }
    });
    connect(m_window, &ui::MainWindow::windowStateChanged, this,
            [this](const QByteArray &) { saveLayout(); });

    if (!paths.isEmpty()) {
        m_window->openLocations(paths);
    }

    m_window->show();
    m_quickSearch->start();
    const int exitCode = exec();
    delete m_window;
    m_window = nullptr;
    return exitCode;
}

void Application::saveLayout()
{
    if (!m_window || !m_workspace || !m_settings) {
        return;
    }
    domain::LayoutConfig config = m_workspace->layout();
    config.windowGeometry = QString::fromLatin1(m_window->saveGeometry().toBase64());
    m_settings->setValue(QStringLiteral("layout"), config.toJson());
    QString error;
    if (!m_settings->save(&error)) {
        qWarning().noquote() << QStringLiteral("保存会话布局失败：%1").arg(error);
    }
}

int Application::forwardToPrimary(const QStringList &paths)
{
    QString error;
    if (!m_singleInstance->notifyPrimary(paths, &error)) {
        qWarning().noquote() << QStringLiteral("无法连接到已运行的实例：%1").arg(error);
        return 1;
    }
    return 0;
}

} // namespace miaolan
