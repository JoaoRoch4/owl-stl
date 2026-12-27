# owl::qt-core: the Qt part of owl that compiles (the user, 2026-12-14: "A
# owl-stl que ja existe", "Ja tem a pasta external/qt"), next to
# owl::qt-log, owl::external::qt::log (below). Headers in include/owl/external/qt/core/,
# namespace owl::external::qt::core.
#
# It never comes through vcpkg: moc, and later qmlcachegen for Owl.Style and
# Owl.Controls, must be the Qt of the app that links it. So an app takes this
# folder from source, at the same commit as its port's REF:
#   FetchContent_Declare(owlqt ... SOURCE_SUBDIR src/external/qt)
# and owl-stl itself builds it with -DOWL_QT=ON (off by default: maestro-build
# has no Qt).
cmake_minimum_required(VERSION 3.21)

# The repository's root, whichever project added this folder.
# ABSOLUTE, not cmake_path NORMALIZE: that keeps a trailing slash, and the
# comparison with CMAKE_SOURCE_DIR below never matched.
get_filename_component(owl_qt_root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

# The package's version, read from the root's project(): the app compares it
# with the one vcpkg gave (find_package(owl)), so the headers of both come
# from the same commit.
file(STRINGS "${owl_qt_root}/CMakeLists.txt" owl_qt_project
    REGEX "^project\\(owl VERSION ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" owl_qt_version
    "${owl_qt_project}")

# The app has usually found its Qt already; owl::qt-core needs Core, and
# owl::qt-image Gui.
if(NOT TARGET Qt6::Core OR NOT TARGET Qt6::Gui)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui)
endif()

add_library(owl-qt-core STATIC core/naturalorder.cpp)
add_library(owl::qt-core ALIAS owl-qt-core)
set_target_properties(owl-qt-core PROPERTIES
    EXPORT_NAME qt-core
    # A property of our own, read by the app: get_target_property(...
    # owl::qt-core OWL_VERSION).
    OWL_VERSION "${owl_qt_version}")
target_compile_features(owl-qt-core PUBLIC cxx_std_23)
target_include_directories(owl-qt-core PUBLIC
    $<BUILD_INTERFACE:${owl_qt_root}/include>)
target_link_libraries(owl-qt-core PUBLIC Qt6::Core)

# owl::qt-image: the image viewer drawn in GPU texture tiles (the user,
# 2026-12-15: "Vai pelo visualizador próprio de ponta a ponta usando a gpu",
# "coloca ele na STL e só chama pelo código do app"). Headers in
# include/owl/external/qt/image/, namespace owl::external::qt::image.
# The headers with Q_OBJECT are listed too, for AUTOMOC to see them.
add_library(owl-qt-image STATIC
    image/tilegrid.cpp
    image/tiledecoder.cpp
    ${owl_qt_root}/include/owl/external/qt/image/tiledecoder.h)
add_library(owl::qt-image ALIAS owl-qt-image)
set_target_properties(owl-qt-image PROPERTIES
    EXPORT_NAME qt-image
    AUTOMOC ON
    OWL_VERSION "${owl_qt_version}")
target_compile_features(owl-qt-image PUBLIC cxx_std_23)
target_include_directories(owl-qt-image PUBLIC
    $<BUILD_INTERFACE:${owl_qt_root}/include>)
target_link_libraries(owl-qt-image PUBLIC Qt6::Core Qt6::Gui)

# owl::qt-log: owl::external::qt::log's thread, ring, bridge and what of its
# Logger is no template (headers only until 0.22.0). On owl::owl, which an app
# has from find_package(owl); one that takes this folder alone, for
# owl::qt-core, goes without it.
set(owl_qt_targets owl-qt-core owl-qt-image)
if(TARGET owl::owl)
    add_library(owl-qt-log STATIC
        log/bridge.cpp
        log/logger.cpp
        log/logthread.cpp
        log/ring.cpp)
    add_library(owl::qt-log ALIAS owl-qt-log)
    set_target_properties(owl-qt-log PROPERTIES
        EXPORT_NAME qt-log
        OWL_VERSION "${owl_qt_version}")
    target_compile_features(owl-qt-log PUBLIC cxx_std_23)
    target_include_directories(owl-qt-log PUBLIC
        $<BUILD_INTERFACE:${owl_qt_root}/include>)
    target_link_libraries(owl-qt-log PUBLIC owl::owl Qt6::Core)
    list(APPEND owl_qt_targets owl-qt-log)

    # owl::qt-async: owl::async::thread<QThread>, the pool's task and the
    # event loop that owl::async's watchdog counts (the user,
    # 2026-12-22: "você põe a JThread e a QThread na STL").
    add_library(owl-qt-async STATIC async/thread.cpp)
    add_library(owl::qt-async ALIAS owl-qt-async)
    set_target_properties(owl-qt-async PROPERTIES
        EXPORT_NAME qt-async
        OWL_VERSION "${owl_qt_version}")
    target_compile_features(owl-qt-async PUBLIC cxx_std_23)
    target_include_directories(owl-qt-async PUBLIC
        $<BUILD_INTERFACE:${owl_qt_root}/include>)
    target_link_libraries(owl-qt-async PUBLIC owl::owl Qt6::Core)
    list(APPEND owl_qt_targets owl-qt-async)

    # owl::qt-agent: how an agent drives a Qt Quick app (the user,
    # 2026-12-27: "vai ter que fazer uma api de interacao de agente na stl";
    # "começa só pelo Qt"). Headers in include/owl/external/qt/agent/,
    # namespace owl::external::qt::agent; docs/superpowers/specs/
    # 2026-12-27-owl-agent-design.md. Off by default (OWL_QT_AGENT): it needs
    # Qt Quick, Network and Test, which owl::qt-core doesn't.
    if(OWL_QT_AGENT)
        find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Network Test)
        add_library(owl-qt-agent STATIC
            agent/agent.cpp
            agent/alarm.cpp
            agent/appside.cpp
            agent/film.cpp
            agent/finger.cpp
            agent/http.cpp
            agent/routes.cpp
            agent/scene.cpp
            agent/server.cpp
            agent/settle.cpp
            ${owl_qt_root}/include/owl/external/qt/agent/agent.h
            ${owl_qt_root}/include/owl/external/qt/agent/alarm.h
            ${owl_qt_root}/include/owl/external/qt/agent/film.h
            ${owl_qt_root}/include/owl/external/qt/agent/finger.h
            ${owl_qt_root}/include/owl/external/qt/agent/settle.h)
        add_library(owl::qt-agent ALIAS owl-qt-agent)
        set_target_properties(owl-qt-agent PROPERTIES
            EXPORT_NAME qt-agent
            AUTOMOC ON
            OWL_VERSION "${owl_qt_version}")
        target_compile_features(owl-qt-agent PUBLIC cxx_std_23)
        target_include_directories(owl-qt-agent PUBLIC
            $<BUILD_INTERFACE:${owl_qt_root}/include>)
        target_link_libraries(owl-qt-agent
            PUBLIC owl::owl owl::qt-log owl::qt-async Qt6::Core Qt6::Gui
                Qt6::Quick Qt6::Network
            PRIVATE Qt6::Test)
        list(APPEND owl_qt_targets owl-qt-agent)
    endif()
endif()

# Inside owl-stl's own build: -O3 like the rest of the library, and its
# warnings. An app's build keeps its own flags.
foreach(owl_qt_target IN LISTS owl_qt_targets)
    if(COMMAND owl_speed)
        owl_speed(${owl_qt_target})
    endif()
    if(owl_qt_root STREQUAL CMAKE_SOURCE_DIR)
        owl_warnings(${owl_qt_target})
    endif()
endforeach()
