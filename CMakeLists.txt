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

add_executable(miaolan
    src/main.cpp
    src/app/Application.cpp
    src/infra/Logger.cpp
    src/infra/PathUtils.cpp
    src/platform/linux/SingleInstance.cpp
    src/services/settings/SettingsStore.cpp
    src/ui/mainwindow/MainWindow.cpp
    src/ui/pane/PaneWidget.cpp
)

target_include_directories(miaolan PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_compile_options(miaolan PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
target_link_libraries(miaolan PRIVATE Qt5::Core Qt5::Gui Qt5::Widgets Qt5::Network)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt5 5.12 REQUIRED COMPONENTS Test)
    add_executable(test_infra
        tests/unit/test_infra.cpp
        src/infra/PathUtils.cpp
    )
    target_include_directories(test_infra PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
    )
    target_compile_options(test_infra PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
    target_link_libraries(test_infra PRIVATE Qt5::Core Qt5::Test)
    add_test(NAME infra COMMAND test_infra)
endif()

include(cmake/MiaolanPackaging.cmake)
