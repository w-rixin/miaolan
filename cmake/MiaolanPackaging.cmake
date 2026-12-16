# 安装规则与 CPack DEB 配置（麒麟 V10 / focal 基线）

install(TARGETS miaolan RUNTIME DESTINATION bin)
install(FILES packaging/kylin/miaolan.desktop DESTINATION share/applications)
install(FILES packaging/kylin/icons/miaolan.svg
        DESTINATION share/icons/hicolor/scalable/apps)
install(FILES packaging/kylin/miaolan.appdata.xml
        DESTINATION share/metainfo)

set(CPACK_PACKAGE_NAME "miaolan")
set(CPACK_PACKAGE_VENDOR "miaolan")
set(CPACK_PACKAGE_CONTACT "w-rixin <w-rixin@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "秒览 - 银河麒麟双栏文件管理器")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_GENERATOR "DEB")

set(CPACK_DEBIAN_PACKAGE_NAME "miaolan")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "w-rixin <w-rixin@users.noreply.github.com>")
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/w-rixin/miaolan")
# 只列 focal / 麒麟 V10 确实存在的包名（focal 是 libqt5*5a，不是 noble 的 t64 包）
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "libc6 (>= 2.31), libqt5core5a, libqt5gui5, libqt5widgets5, libqt5network5, libarchive13, libsqlite3-0, libxcb1, libxcb-keysyms1, libcurl4, libssl1.1")
# 脚本扩展为可选编译开关：仅在开启时依赖 QtQml（与默认打包解耦）。
if(MIAOLAN_ENABLE_SCRIPTING)
    string(APPEND CPACK_DEBIAN_PACKAGE_DEPENDS ", libqt5qml5")
endif()
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
# 安装/卸载后刷新桌面数据库与图标缓存（均带 command -v 保护，失败不阻断 dpkg）。
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
    "${CMAKE_SOURCE_DIR}/packaging/kylin/postinst"
    "${CMAKE_SOURCE_DIR}/packaging/kylin/postrm")

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "arm64")
else()
    set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")
endif()
set(CPACK_PACKAGE_FILE_NAME "miaolan_${PROJECT_VERSION}_${CPACK_DEBIAN_PACKAGE_ARCHITECTURE}")

include(CPack)
