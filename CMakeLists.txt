cmake_minimum_required(VERSION 3.16)

# 单一版本源：仓库根 VERSION（x.y.z）。改版本只改这一个文件（scripts/bump-version.sh）。
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" MIAOLAN_VERSION LIMIT_COUNT 1)
string(STRIP "${MIAOLAN_VERSION}" MIAOLAN_VERSION)

project(miaolan VERSION ${MIAOLAN_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt5 5.12 REQUIRED COMPONENTS Core Gui Widgets Network)

# VERSION → 生成版本头（main.cpp 与测试使用，禁止手写版本号）
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/miaolan_version.h"
    @ONLY
)

# 核心静态库：除 main.cpp 外的全部源码（应用与测试共用）
add_library(miaolan_core STATIC
    src/app/Application.cpp
    src/commands/CommandRegistry.cpp
    src/commands/PaneController.cpp
    src/commands/PaneControllerSettings.cpp
    src/commands/TreeController.cpp
    src/commands/WorkspaceController.cpp
    src/domain/FileTypes.cpp
    src/domain/LayoutConfig.cpp
    src/domain/NavigationHistory.cpp
    src/domain/PaneState.cpp
    src/domain/TabState.cpp
    src/infra/FormatUtils.cpp
    src/infra/Logger.cpp
    src/infra/NameFilter.cpp
    src/infra/PathUtils.cpp
    src/infra/WildcardMatcher.cpp
    src/platform/linux/InotifyWatcher.cpp
    src/platform/linux/SingleInstance.cpp
    src/services/browse/Favorites.cpp
    src/services/browse/FileViewOrder.cpp
    src/services/browse/PlacesProvider.cpp
    src/services/filesystem/DirectoryLoader.cpp
    src/services/settings/SettingsStore.cpp
    src/ui/fileview/FileItemDelegate.cpp
    src/ui/fileview/FileListModel.cpp
    src/ui/fileview/FileView.cpp
    src/ui/fileview/IconProvider.cpp
    src/ui/mainwindow/MainWindow.cpp
    src/ui/mainwindow/MainWindowCommands.cpp
    src/ui/pane/AddressBar.cpp
    src/ui/pane/PaneWidget.cpp
    src/ui/pane/PaneWidgetState.cpp
    src/ui/quicksearch/QuickSearchPlaceholder.cpp
    src/ui/sidebar/SidebarWidget.cpp
    src/ui/tree/FolderTreeModel.cpp
    src/ui/tree/FolderTreeWidget.cpp
)

target_include_directories(miaolan_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_compile_options(miaolan_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
target_link_libraries(miaolan_core PUBLIC Qt5::Core Qt5::Gui Qt5::Widgets Qt5::Network)

add_executable(miaolan src/main.cpp)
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
endif()

include(cmake/MiaolanPackaging.cmake)
