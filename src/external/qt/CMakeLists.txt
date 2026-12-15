# owl::qt-core: the Qt part of owl that compiles (the user, 2026-12-14: "A
# owl-stl que ja existe", "Ja tem a pasta external/qt"), next to the
# header-only owl::external::qt::log. Headers in include/owl/external/qt/core/,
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

# The app has usually found its Qt already; this folder only needs Core.
if(NOT TARGET Qt6::Core)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Core)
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

# Inside owl-stl's own build: -O3 like the rest of the library, and its
# warnings. An app's build keeps its own flags.
if(COMMAND owl_speed)
    owl_speed(owl-qt-core)
endif()
if(owl_qt_root STREQUAL CMAKE_SOURCE_DIR)
    target_compile_options(owl-qt-core PRIVATE
        "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wsign-conversion;-Wold-style-cast>")
endif()
