cmake_minimum_required(VERSION 3.21)
project(AeroBubbles VERSION 0.5.5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
# kcoreaddons_add_plugin() builds a static archive when this is off, and a
# static effect is never installed into kwin/effects/plugins.
set(BUILD_SHARED_LIBS ON)

find_package(ECM 6.30 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMSetupQtPluginMacroNames)

find_package(Qt6 6.8 CONFIG REQUIRED COMPONENTS Core Quick Widgets DBus Multimedia)
find_package(KF6CoreAddons CONFIG REQUIRED)
find_package(KF6 REQUIRED COMPONENTS GlobalAccel KCMUtils Config)
find_package(KWin CONFIG REQUIRED)

# KWin 6.8's installed KWinConfig.cmake references
# @PACKAGE_SETUP_KWIN_AUTOMOC_VARIABLES@, but CMakeLists.txt only fills
# PACKAGE_SETUP_KWINEFFECTS_AUTOMOC_VARIABLES. The substitution is empty, so
# find_package(KWin) does not teach automoc about KWIN_EFFECT_FACTORY*.
# moc then skips main.cpp, the .so has no Qt plugin metadata, and both
# KPluginMetaData::findPlugins() and the Desktop Effects KCM ignore it.
# The json path is the second macro argument. MACRO_NAMES is enough for moc
# to embed it; ECM 6.18+ rejects mixing this with JSON_ARG2.
# AUTOGEN_TARGET_DEPENDS below rebuilds the plugin when the json changes.
ecm_setup_qtplugin_macro_names(
    MACRO_NAMES
        "KWIN_EFFECT_FACTORY"
        "KWIN_EFFECT_FACTORY_ENABLED"
        "KWIN_EFFECT_FACTORY_SUPPORTED"
        "KWIN_EFFECT_FACTORY_SUPPORTED_ENABLED"
        "K_PLUGIN_CLASS_WITH_JSON"
)

kcoreaddons_add_plugin(aerobubbles
    SOURCES
        src/aerobubbles.cpp
        src/aerobubbles.h
        src/main.cpp
    INSTALL_NAMESPACE "kwin/effects/plugins"
)

# KWin's effect loader matches the plugin id to the filename without a lib prefix.
set_target_properties(aerobubbles PROPERTIES PREFIX "")
set_property(TARGET aerobubbles APPEND PROPERTY AUTOMOC_MACRO_NAMES
    "KWIN_EFFECT_FACTORY"
    "KWIN_EFFECT_FACTORY_ENABLED"
    "KWIN_EFFECT_FACTORY_SUPPORTED"
    "KWIN_EFFECT_FACTORY_SUPPORTED_ENABLED"
)
set_property(TARGET aerobubbles APPEND PROPERTY AUTOGEN_TARGET_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/aerobubbles.json"
)

target_link_libraries(aerobubbles PRIVATE
    KWin::kwin
    Qt6::Core
    Qt6::Quick
    Qt6::Multimedia
    KF6::CoreAddons
    KF6::GlobalAccel
    KF6::ConfigCore
)

# A standalone KCModule lets System Settings expose the effect's sliders.
kcoreaddons_add_plugin(kwin_aerobubbles_config
    SOURCES
        src/aerobubbles_config.cpp
        src/aerobubbles_config.h
        src/aerobubbles_config.json
    INSTALL_NAMESPACE "kwin/effects/configs"
)
set_target_properties(kwin_aerobubbles_config PROPERTIES PREFIX "")
set_property(TARGET kwin_aerobubbles_config APPEND PROPERTY AUTOMOC_MACRO_NAMES
    "K_PLUGIN_CLASS_WITH_JSON"
)
set_property(TARGET kwin_aerobubbles_config APPEND PROPERTY AUTOGEN_TARGET_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/aerobubbles_config.json"
)
target_link_libraries(kwin_aerobubbles_config PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::DBus
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::KCMUtils
)

install(FILES
    data/main.qml
    data/bubble-blue.png
    data/bubble-red.png
    data/bubble-purple.png
    data/pop-1.wav
    data/pop-2.wav
    data/pop-3.wav
    data/pop-4.wav
    data/pop-5.wav
    DESTINATION "${KDE_INSTALL_DATADIR}/kwin/effects/aerobubbles"
)
