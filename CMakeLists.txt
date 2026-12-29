cmake_minimum_required(VERSION 3.30)

project(PlankSecurity VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(QT_MIN_VERSION "6.11.0")
set(KF6_MIN_VERSION "6.14.0")

find_package(ECM ${KF6_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQmlModule)
include(ECMFindQmlModule)
include(FeatureSummary)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 DBus Network WebSockets Multimedia)
find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS CoreAddons I18n Kirigami)
find_package(LayerShellQt REQUIRED)
# For pressing keys through KWin, the remote control from Home Assistant
find_package(Wayland 1.15 REQUIRED COMPONENTS Client)
find_package(WaylandScanner REQUIRED)

ecm_find_qmlmodule(org.kde.bigscreen.ui 1.0)

add_subdirectory(app)

install(FILES io.github.plankstream.PlankSecurity.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES io.github.plankstream.PlankSecurity.svg DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps/)
# The full path in Exec lets KWin match this program to the file, which asks for fake input (pressing keys)
configure_file(data/io.github.plankstream.PlankSecurity.desktop.in ${CMAKE_CURRENT_BINARY_DIR}/io.github.plankstream.PlankSecurity.desktop @ONLY)
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/io.github.plankstream.PlankSecurity.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES data/io.github.plankstream.PlankSecurity.autostart.desktop DESTINATION ${KDE_INSTALL_AUTOSTARTDIR} RENAME io.github.plankstream.PlankSecurity.desktop)

# The Cockpit page, packaged on its own as cockpit-planksecurity
install(FILES cockpit/manifest.json cockpit/index.html cockpit/app.js cockpit/app.css
        DESTINATION ${KDE_INSTALL_DATADIR}/cockpit/planksecurity)

if(EXISTS ${CMAKE_SOURCE_DIR}/po)
    ki18n_install(po)
endif()

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
