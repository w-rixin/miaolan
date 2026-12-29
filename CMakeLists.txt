cmake_minimum_required(VERSION 3.16)

# 单一版本源：仓库根 VERSION（x.y.z）。改版本只改这一个文件（scripts/bump-version.sh）。
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" MIAOLAN_VERSION LIMIT_COUNT 1)
string(STRIP "${MIAOLAN_VERSION}" MIAOLAN_VERSION)

project(miaolan VERSION ${MIAOLAN_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt5 5.12 REQUIRED COMPONENTS Core Gui Widgets Network)
find_package(LibArchive REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)
# 脚本扩展（M5 评估）：默认关闭；开启时依赖 Qt5Qml 的 QJSEngine（可选高级功能）。
option(MIAOLAN_ENABLE_SCRIPTING "启用 QJSEngine 脚本扩展（需 Qt5Qml 开发包）" OFF)
if(MIAOLAN_ENABLE_SCRIPTING)
    find_package(Qt5 5.12 REQUIRED COMPONENTS Qml)
endif()
# 全局热键抓取（X11 xcb grab_key）依赖
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED xcb xcb-keysyms)

# VERSION → 生成版本头（main.cpp 与测试使用，禁止手写版本号）
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/miaolan_version.h"
    @ONLY
)

# 核心静态库：除 main.cpp 外的全部源码（应用与测试共用）
add_library(miaolan_core STATIC
    src/app/Application.cpp
    src/commands/AppearanceController.cpp
    src/commands/CommandRegistry.cpp
    src/commands/ContextMenuController.cpp
    src/commands/DiffController.cpp
    src/commands/ExpansionController.cpp
    src/commands/FileActions.cpp
    src/commands/FileActionsBurn.cpp
    src/commands/FileActionsCompress.cpp
    src/commands/FileActionsDocuments.cpp
    src/commands/FileActionsOpen.cpp
    src/commands/FileActionsClipboard.cpp
    src/commands/FileActionsChecksum.cpp
    src/commands/FileActionsHistory.cpp
    src/commands/FileActionsTerminal.cpp
    src/commands/FileActionsAttributes.cpp
    src/commands/FileActionsConvert.cpp
    src/commands/FileActionsArchive.cpp
    src/commands/FileActionsArchiveEdit.cpp
    src/commands/FileTypeController.cpp
    src/commands/FindToolsController.cpp
    src/commands/GlobalHotkeyController.cpp
    src/commands/IntegrationController.cpp
    src/commands/LayoutController.cpp
    src/commands/LanchatSendController.cpp
    src/commands/MetadataController.cpp
    src/commands/PaneController.cpp
    src/commands/PaneControllerPath.cpp
    src/commands/PaneControllerExpansion.cpp
    src/commands/PaneControllerMetadata.cpp
    src/commands/PaneControllerRemote.cpp
    src/commands/PaneControllerSelection.cpp
    src/commands/PaneControllerFolderSize.cpp
    src/commands/PaneControllerTabs.cpp
    src/commands/PaneControllerInfo.cpp
    src/commands/PaneControllerSettings.cpp
    src/commands/PaneControllerState.cpp
    src/commands/PreviewController.cpp
    src/commands/QuickSearchController.cpp
    src/commands/QuickSearchControllerRemote.cpp
    src/commands/RemoteController.cpp
    src/commands/RemoteControllerActions.cpp
    src/commands/RemoteControllerCopy.cpp
    src/commands/RemoteControllerTransfer.cpp
    src/commands/ScriptController.cpp
    src/commands/SearchPresetController.cpp
    src/commands/SyncController.cpp
    src/commands/SendToController.cpp
    src/commands/ShortcutController.cpp
    src/commands/ShortcutControllerPresets.cpp
    src/commands/ShortcutPresets.cpp
    src/commands/TreeController.cpp
    src/commands/ToolbarController.cpp
    src/commands/TabPreviewController.cpp
    src/commands/TrashController.cpp
    src/commands/TextEditController.cpp
    src/commands/WorkspaceController.cpp
    src/commands/WorkspaceControllerMetadata.cpp
    src/commands/WorkspaceControllerColumns.cpp
    src/commands/WorkspaceControllerLayout.cpp
    src/commands/WorkspaceControllerSwap.cpp
    src/domain/AttributeChanges.cpp
    src/domain/FileTypeRule.cpp
    src/domain/FileTypes.cpp
    src/domain/GlobalShortcut.cpp
    src/domain/ImageConversion.cpp
    src/domain/TextDiff.cpp
    src/domain/LayoutConfig.cpp
    src/domain/MimeApps.cpp
    src/domain/NavigationHistory.cpp
    src/domain/PaneState.cpp
    src/domain/RemoteModels.cpp
    src/domain/RemotePaths.cpp
    src/domain/Rename.cpp
    src/domain/Selection.cpp
    src/domain/SearchPreset.cpp
    src/domain/SyncModels.cpp
    src/domain/SyncPlan.cpp
    src/domain/SendToTarget.cpp
    src/domain/TabState.cpp
    src/domain/ThemeTokens.cpp
    src/infra/FormatUtils.cpp
    src/infra/Logger.cpp
    src/infra/NameFilter.cpp
    src/infra/Checksum.cpp
    src/infra/PathUtils.cpp
    src/infra/TextCodec.cpp
    src/infra/WildcardMatcher.cpp
    src/platform/linux/DefaultFileManager.cpp
    src/platform/linux/DesktopLauncher.cpp
    src/platform/linux/TerminalLauncher.cpp
    src/platform/linux/DesktopLauncherAssoc.cpp
    src/platform/linux/DiscBurner.cpp
    src/platform/linux/GlobalHotkey.cpp
    src/platform/linux/InotifyTreeWatcher.cpp
    src/platform/linux/InotifyWatcher.cpp
    src/platform/linux/SingleInstance.cpp
    src/platform/linux/Trash.cpp
    src/services/diff/TextDiff.cpp
    src/services/browse/Favorites.cpp
    src/services/browse/FileViewOrder.cpp
    src/services/browse/MountScanner.cpp
    src/services/browse/MountScannerActions.cpp
    src/services/browse/PlacesProvider.cpp
    src/services/filesystem/ArchiveNavigator.cpp
    src/services/filesystem/ArchiveReader.cpp
    src/services/filesystem/ArchiveReaderExtract.cpp
    src/services/filesystem/ArchiveReaderSupport.cpp
    src/services/filesystem/ArchiveWriter.cpp
    src/services/filesystem/ArchiveEditor.cpp
    src/services/filesystem/AttributeEditor.cpp
    src/services/filesystem/DirectoryLoader.cpp
    src/services/filesystem/DirectorySizeCounter.cpp
    src/services/filesystem/EntryInspector.cpp
    src/services/image/ImageConverter.cpp
    src/services/metadata/MetadataStore.cpp
    src/services/operations/DocumentTemplate.cpp
    src/services/operations/FileOps.cpp
    src/services/operations/OperationEngine.cpp
    src/services/operations/OperationEngineHistory.cpp
    src/services/operations/OperationWorker.cpp
    src/services/operations/OperationWorkerAux.cpp
    src/services/operations/OperationWorkerExtract.cpp
    src/services/operations/OperationWorkerArchive.cpp
    src/services/operations/OperationWorkerRename.cpp
    src/services/preview/CompoundFile.cpp
    src/services/preview/PreviewArchive.cpp
    src/services/preview/PreviewMedia.cpp
    src/services/preview/PreviewPdf.cpp
    src/services/preview/PreviewService.cpp
    src/services/preview/PreviewText.cpp
    src/services/preview/ThumbnailProvider.cpp
    src/services/preview/ThumbnailCache.cpp
    src/services/preview/WordDocText.cpp
    src/services/rename/RenamePlan.cpp
    src/services/search/DuplicateFinder.cpp
    src/services/search/ContentIndexer.cpp
    src/services/search/IndexStore.cpp
    src/services/search/IndexStoreContent.cpp
    src/services/search/IndexStoreEntries.cpp
    src/services/search/IndexStoreSource.cpp
    src/services/search/LocalScanner.cpp
    src/services/search/MemoryIndex.cpp
    src/services/search/RecursiveFinder.cpp
    src/services/search/RemoteIndexer.cpp
    src/services/search/SearchEngine.cpp
    src/services/search/SearchFilter.cpp
    src/services/search/SearchService.cpp
    src/services/search/SearchServiceRemote.cpp
    src/services/search/SearchServiceContent.cpp
    src/services/search/SearchServiceLifecycle.cpp
    src/services/remote/CredentialStore.cpp
    src/services/remote/RemoteClient.cpp
    src/services/remote/RemoteClientOps.cpp
    src/services/remote/RemoteClientTransfer.cpp
    src/services/remote/RemoteTransfer.cpp
    src/services/remote/RemoteDav.cpp
    src/services/remote/RemoteListing.cpp
    src/services/rename/RenameTemplate.cpp
    src/services/settings/ConfigTransfer.cpp
    src/services/sync/DirectoryComparer.cpp
    src/services/settings/SettingsStore.cpp
    src/ui/dialogs/BatchRenameDialog.cpp
    src/ui/dialogs/BurnDialog.cpp
    src/ui/dialogs/ChecksumDialog.cpp
    src/ui/dialogs/ColumnSettingsDialog.cpp
    src/ui/dialogs/CommandPaletteDialog.cpp
    src/ui/dialogs/ContextMenuDialog.cpp
    src/ui/dialogs/DiffDialog.cpp
    src/ui/dialogs/CompressDialog.cpp
    src/ui/dialogs/OperationHistoryDialog.cpp
    src/ui/dialogs/ConflictDialog.cpp
    src/ui/dialogs/DuplicateFilesDialog.cpp
    src/ui/dialogs/FileTypeSettingsDialog.cpp
    src/ui/dialogs/FileTypeSettingsDialogActions.cpp
    src/ui/dialogs/GlobalHotkeyDialog.cpp
    src/ui/dialogs/ImageConvertDialog.cpp
    src/ui/dialogs/ImageViewerDialog.cpp
    src/ui/dialogs/IndexSettingsDialog.cpp
    src/ui/dialogs/IndexSettingsDialogRemote.cpp
    src/ui/dialogs/LayoutManagerDialog.cpp
    src/ui/dialogs/MetadataDialog.cpp
    src/ui/dialogs/MetadataFilterDialog.cpp
    src/ui/dialogs/OpenWithDialog.cpp
    src/ui/dialogs/PropertiesDialog.cpp
    src/ui/dialogs/PropertiesDialogEdit.cpp
    src/ui/dialogs/RemoteDialog.cpp
    src/ui/dialogs/RemoteDialogForm.cpp
    src/ui/dialogs/RemoteDialogActions.cpp
    src/ui/dialogs/SendTargetsDialog.cpp
    src/ui/dialogs/ToolbarSettingsDialog.cpp
    src/ui/dialogs/RecursiveFindDialog.cpp
    src/ui/dialogs/ScriptDialog.cpp
    src/ui/dialogs/SyncDialog.cpp
    src/ui/dialogs/SyncDialogActions.cpp
    src/ui/dialogs/TaskQueueDialog.cpp
    src/ui/dialogs/TrashDialog.cpp
    src/ui/dialogs/TextEditorDialog.cpp
    src/ui/dialogs/ShortcutSettingsDialog.cpp
    src/ui/dialogs/ShortcutSettingsDialogSchemes.cpp
    src/ui/fileview/FileItemDelegate.cpp
    src/ui/fileview/FileListModelEdit.cpp
    src/ui/fileview/FileListModel.cpp
    src/ui/fileview/FileListModelTree.cpp
    src/ui/fileview/FileListModelMeta.cpp
    src/ui/fileview/FileView.cpp
    src/ui/fileview/FileViewAppearance.cpp
    src/ui/fileview/FileViewEmptyState.cpp
    src/ui/fileview/FileViewFade.cpp
    src/ui/fileview/FileViewInteraction.cpp
    src/ui/fileview/EmptyStateWidget.cpp
    src/ui/fileview/IconGridDelegate.cpp
    src/ui/fileview/MillerView.cpp
    src/ui/fileview/MillerViewColumns.cpp
    src/ui/fileview/IconProvider.cpp
    src/ui/fileview/MetadataVisuals.cpp
    src/ui/MenuIcons.cpp
    src/ui/mainwindow/MainWindow.cpp
    src/ui/mainwindow/MainWindowDensity.cpp
    src/ui/mainwindow/FlatMenuBar.cpp
    src/ui/mainwindow/MainWindowTitle.cpp
    src/ui/mainwindow/MainWindowAppearance.cpp
    src/ui/mainwindow/MainWindowArchive.cpp
    src/ui/mainwindow/MainWindowArchiveEdit.cpp
    src/ui/mainwindow/MainWindowBatchRename.cpp
    src/ui/mainwindow/MainWindowCommands.cpp
    src/ui/mainwindow/MainWindowCustomize.cpp
    src/ui/mainwindow/MainWindowDocuments.cpp
    src/ui/mainwindow/MainWindowFileActions.cpp
    src/ui/mainwindow/MainWindowHistory.cpp
    src/ui/mainwindow/MainWindowChecksum.cpp
    src/ui/mainwindow/MainWindowTerminal.cpp
    src/ui/mainwindow/MainWindowToast.cpp
    src/ui/mainwindow/MainWindowFileOps.cpp
    src/ui/mainwindow/MainWindowExtras.cpp
    src/ui/mainwindow/MainWindowImage.cpp
    src/ui/mainwindow/MainWindowLayout.cpp
    src/ui/mainwindow/MainWindowRemote.cpp
    src/ui/mainwindow/MainWindowSearch.cpp
    src/ui/mainwindow/MainWindowTools.cpp
    src/ui/mainwindow/TitleBar.cpp
    src/ui/operations/OperationUi.cpp
    src/ui/pane/AddressBar.cpp
    src/ui/pane/AddressBarCompletion.cpp
    src/ui/pane/AddressBarHistory.cpp
    src/ui/pane/PaneWidget.cpp
    src/ui/pane/PaneWidgetMiller.cpp
    src/ui/pane/PaneWidgetAppearance.cpp
    src/ui/pane/PaneWidgetFilter.cpp
    src/ui/pane/PaneWidgetActions.cpp
    src/ui/pane/PaneWidgetArchive.cpp
    src/ui/pane/PaneWidgetTabs.cpp
    src/ui/pane/PaneWidgetPreview.cpp
    src/ui/pane/PaneWidgetRemote.cpp
    src/ui/pane/PaneWidgetRemoteActions.cpp
    src/ui/pane/PaneWidgetRemoteUpload.cpp
    src/ui/pane/PaneTabBar.cpp
    src/ui/pane/PaneWidgetState.cpp
    src/ui/pane/PaneWidgetStatus.cpp
    src/ui/preview/PreviewPanel.cpp
    src/ui/preview/PreviewPanelHighlight.cpp
    src/ui/preview/PreviewPanelPaging.cpp
    src/ui/quicksearch/QuickSearchPanel.cpp
    src/ui/quicksearch/QuickSearchPanelColumns.cpp
    src/ui/quicksearch/QuickSearchPanelPreset.cpp
    src/ui/quicksearch/QuickSearchPanelSearch.cpp
    src/ui/quicksearch/SearchResultModel.cpp
    src/ui/sidebar/SidebarWidget.cpp
    src/ui/theme/ThemeManager.cpp
    src/ui/tree/FolderTreeModel.cpp
    src/ui/tree/FolderTreeWidget.cpp
    src/ui/widgets/TypeFilterCombo.cpp
    src/ui/widgets/ToastWidget.cpp
)

target_include_directories(miaolan_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    ${LibArchive_INCLUDE_DIRS}
    ${SQLite3_INCLUDE_DIRS}
    ${CURL_INCLUDE_DIRS}
)
target_include_directories(miaolan_core PRIVATE ${XCB_INCLUDE_DIRS})
target_compile_options(miaolan_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror ${XCB_CFLAGS_OTHER})
target_link_libraries(miaolan_core PUBLIC Qt5::Core Qt5::Gui Qt5::Widgets Qt5::Network
                      ${LibArchive_LIBRARIES} ${SQLite3_LIBRARIES} CURL::libcurl OpenSSL::Crypto)
target_link_libraries(miaolan_core PRIVATE ${XCB_LIBRARIES})
if(MIAOLAN_ENABLE_SCRIPTING)
    target_compile_definitions(miaolan_core PRIVATE MIAOLAN_ENABLE_SCRIPTING=1)
    target_link_libraries(miaolan_core PRIVATE Qt5::Qml)
endif()

add_executable(miaolan src/main.cpp resources.qrc)
target_link_libraries(miaolan PRIVATE miaolan_core)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt5 5.12 REQUIRED COMPONENTS Test)

    add_executable(test_infra tests/unit/test_infra.cpp)
    target_link_libraries(test_infra PRIVATE miaolan_core Qt5::Test)
    add_test(NAME infra COMMAND test_infra)

    add_executable(test_browse tests/unit/test_browse.cpp)
    target_link_libraries(test_browse PRIVATE miaolan_core Qt5::Test)
    add_test(NAME browse COMMAND test_browse)

    add_executable(test_operations tests/unit/test_operations.cpp)
    target_link_libraries(test_operations PRIVATE miaolan_core Qt5::Test)
    add_test(NAME operations COMMAND test_operations)

    add_executable(test_rename tests/unit/test_rename.cpp)
    target_link_libraries(test_rename PRIVATE miaolan_core Qt5::Test)
    add_test(NAME rename COMMAND test_rename)

    add_executable(test_preview tests/unit/test_preview.cpp)
    target_link_libraries(test_preview PRIVATE miaolan_core Qt5::Test)
    add_test(NAME preview COMMAND test_preview)

    add_executable(test_archive tests/unit/test_archive.cpp)
    target_link_libraries(test_archive PRIVATE miaolan_core Qt5::Test)
    add_test(NAME archive COMMAND test_archive)

    add_executable(test_search tests/unit/test_search.cpp)
    target_link_libraries(test_search PRIVATE miaolan_core Qt5::Test)
    add_test(NAME search COMMAND test_search)

    add_executable(test_find tests/unit/test_find.cpp)
    target_link_libraries(test_find PRIVATE miaolan_core Qt5::Test)
    add_test(NAME find COMMAND test_find)

    add_executable(test_metadata tests/unit/test_metadata.cpp)
    target_link_libraries(test_metadata PRIVATE miaolan_core Qt5::Test)
    add_test(NAME metadata COMMAND test_metadata)

    add_executable(test_theme tests/unit/test_theme.cpp)
    target_link_libraries(test_theme PRIVATE miaolan_core Qt5::Test)
    add_test(NAME theme COMMAND test_theme)

    add_executable(test_integration tests/unit/test_integration.cpp)
    target_link_libraries(test_integration PRIVATE miaolan_core Qt5::Test)
    add_test(NAME integration COMMAND test_integration)

    add_executable(test_customize tests/unit/test_customize.cpp)
    target_link_libraries(test_customize PRIVATE miaolan_core Qt5::Test)
    add_test(NAME customize COMMAND test_customize)

    add_executable(test_layout tests/unit/test_layout.cpp)
    target_link_libraries(test_layout PRIVATE miaolan_core Qt5::Test)
    add_test(NAME layout COMMAND test_layout)

    add_executable(test_sendto tests/unit/test_sendto.cpp)
    target_link_libraries(test_sendto PRIVATE miaolan_core Qt5::Test)
    add_test(NAME sendto COMMAND test_sendto)

    add_executable(test_globalhotkey tests/unit/test_globalhotkey.cpp)
    target_link_libraries(test_globalhotkey PRIVATE miaolan_core Qt5::Test)
    add_test(NAME globalhotkey COMMAND test_globalhotkey)

    add_executable(test_filetypes tests/unit/test_filetypes.cpp)
    target_link_libraries(test_filetypes PRIVATE miaolan_core Qt5::Test)
    add_test(NAME filetypes COMMAND test_filetypes)

    add_executable(test_scripting tests/unit/test_scripting.cpp)
    target_link_libraries(test_scripting PRIVATE miaolan_core Qt5::Test)
    add_test(NAME scripting COMMAND test_scripting)

    add_executable(test_sync tests/unit/test_sync.cpp)
    target_link_libraries(test_sync PRIVATE miaolan_core Qt5::Test)
    add_test(NAME sync COMMAND test_sync)

    add_executable(test_searchpreset tests/unit/test_searchpreset.cpp)
    target_link_libraries(test_searchpreset PRIVATE miaolan_core Qt5::Test)
    add_test(NAME searchpreset COMMAND test_searchpreset)

    add_executable(test_remote tests/unit/test_remote.cpp)
    target_link_libraries(test_remote PRIVATE miaolan_core Qt5::Test)
    add_test(NAME remote COMMAND test_remote)

    add_executable(test_attributes tests/unit/test_attributes.cpp)
    target_link_libraries(test_attributes PRIVATE miaolan_core Qt5::Test)
    add_test(NAME attributes COMMAND test_attributes)

    add_executable(test_imageconvert tests/unit/test_imageconvert.cpp)
    target_link_libraries(test_imageconvert PRIVATE miaolan_core Qt5::Test)
    add_test(NAME imageconvert COMMAND test_imageconvert)

    add_executable(test_remotepane tests/unit/test_remotepane.cpp)
    target_link_libraries(test_remotepane PRIVATE miaolan_core Qt5::Test)
    add_test(NAME remotepane COMMAND test_remotepane)

    add_executable(test_remoteindex tests/unit/test_remoteindex.cpp)
    target_link_libraries(test_remoteindex PRIVATE miaolan_core Qt5::Test)
    add_test(NAME remoteindex COMMAND test_remoteindex)

    add_executable(test_extras tests/unit/test_extras.cpp)
    target_link_libraries(test_extras PRIVATE miaolan_core Qt5::Test)
    add_test(NAME extras COMMAND test_extras)
endif()

include(cmake/MiaolanPackaging.cmake)
