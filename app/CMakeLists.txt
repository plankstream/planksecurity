qt_add_executable(planksecurity
    main.cpp
    translations.cpp
    translations.h
    config.cpp
    config.h
    homeassistant.cpp
    homeassistant.h
    overlay.cpp
    overlay.h
    power.cpp
    power.h
    remote.cpp
    remote.h
    keys.cpp
    keys.h
)

ecm_add_wayland_client_protocol(planksecurity PROTOCOL protocols/fake-input.xml BASENAME fake-input)

ecm_add_qml_module(planksecurity
    URI io.github.plankstream.planksecurity
    GENERATE_PLUGIN_SOURCE
    NO_IMPORT_SCAN
    DEPENDENCIES
        QtQuick
        QtMultimedia
        org.kde.bigscreen.ui
        org.kde.kirigami
)

ecm_target_qml_sources(planksecurity SOURCES
    qml/Doorbell.qml
    qml/Main.qml
    qml/SettingsPage.qml
    qml/SignInPage.qml
    qml/TvPower.qml
    qml/HomeAssistantRemote.qml
    qml/Messages.qml
)

qt_add_resources(planksecurity "icon"
    PREFIX "/"
    BASE ".."
    FILES ../io.github.plankstream.PlankSecurity.svg
)

target_compile_definitions(planksecurity PRIVATE
    PROJECT_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(planksecurity PRIVATE
    Qt::Core
    Qt::DBus
    Qt::Gui
    Qt::Multimedia
    Qt::Network
    Qt::Qml
    Qt::Quick
    Qt::QuickControls2
    Qt::WebSockets
    KF6::CoreAddons
    KF6::I18n
    KF6::I18nQml
    LayerShellQt::Interface
    Wayland::Client
)

install(TARGETS planksecurity ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
