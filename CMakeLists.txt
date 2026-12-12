# owl-stl: the ::stl namespace, headers only (the user, 2026-12-07: "faz
# dentro do repo do owl mesmo como um pacote"). HDelegate (a call kept without
# the heap), HTalk (signals and slots on it) and HJni (Java and Kotlin from
# C++, on <jni.h> alone). Nothing of Qt's: maestro-build, which has no Qt,
# uses it too.
#
# Its home is this repository, JoaoRoch4/owl-stl (the user, 2026-12-12: "a
# stl agora é aqui", "o pacote também é aqui agora"). The OwlView takes it
# through vcpkg: the overlay port in its ports/owl-stl downloads a commit of
# this repository and installs it (find_package(owl-stl CONFIG REQUIRED),
# targets owl-stl::owl-stl and, with the port's feature fileinfo,
# owl-stl::fileinfo). The version is the package's, apart from the app's
# VERSION, and the same as the port's: raise it when a header changes, so
# vcpkg's binary cache knows the new one.
#
# owl-stl::fileinfo (src/fileinfo/, the user, 2026-12-08: "faz na owl-stl
# para ser útil em outros apps no futuro, tipo o terminal e editor de texto e
# IDE") is apart and off by default (OWL_STL_FILEINFO): it reads files with
# FFmpeg, TagLib and Exiv2, which a user of ::stl alone, as maestro-build,
# must never pull in.
#
# owl::term (the user, 2026-12-12: maestro's terminal interface as a template
# library, "coloca em owl::term::ui e term::print", "e ::print::color") is
# apart and off by default too (OWL_STL_TERM): owl-stl::term-print, the
# colors and lines of a terminal stream on vcpkg's termcolor (credited in
# NOTICE).
cmake_minimum_required(VERSION 3.21)
project(owl-stl VERSION 0.5.0 LANGUAGES CXX)
# For clangd (build/compile_commands.json).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(OWL_STL_FILEINFO
    "owl-stl::fileinfo: what a file holds, read by FFmpeg, TagLib and Exiv2" OFF)
option(OWL_STL_FFMPEG "owl-stl::fileinfo reads with FFmpeg" ON)
option(OWL_STL_TAGLIB "owl-stl::fileinfo reads with TagLib" ON)
option(OWL_STL_EXIV2 "owl-stl::fileinfo reads with Exiv2" ON)
option(OWL_STL_FILEINFO_TOOLS
    "owl-stl::fileinfo's owl-fileinfo-dump, to check the readers on real files" OFF)
option(OWL_STL_TERM
    "owl-stl::term-print: owl::term's terminal colors and lines, on termcolor" OFF)

add_library(owl-stl INTERFACE)
add_library(owl-stl::owl-stl ALIAS owl-stl)
target_compile_features(owl-stl INTERFACE cxx_std_23)
target_include_directories(owl-stl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)

if(OWL_STL_FILEINFO)
    add_subdirectory(src/fileinfo)
endif()

if(OWL_STL_TERM)
    # termcolor's port installs its CMake package one folder too deep
    # (share/termcolor/termcolor/), so its header is found directly, as
    # maestro-build does.
    find_path(OWL_STL_TERMCOLOR_INCLUDE termcolor/termcolor.hpp REQUIRED)
    add_library(owl-stl-term-print INTERFACE)
    add_library(owl-stl::term-print ALIAS owl-stl-term-print)
    set_target_properties(owl-stl-term-print PROPERTIES EXPORT_NAME term-print)
    target_compile_features(owl-stl-term-print INTERFACE cxx_std_23)
    target_include_directories(owl-stl-term-print INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${OWL_STL_TERMCOLOR_INCLUDE}>
        $<INSTALL_INTERFACE:include>)
    # Every owl::term header compiled on its own, once, with the values it
    # pins checked (and clangd's flags for the headers): only when this is
    # the project being built.
    if(PROJECT_IS_TOP_LEVEL)
        add_library(owl-stl-term-headers OBJECT src/term/headers.cpp)
        target_link_libraries(owl-stl-term-headers PRIVATE owl-stl-term-print)
    endif()
endif()

# Installed only as a project of its own (vcpkg); inside another project's
# build it is a part of the tree. owl-stl::fileinfo goes into the same
# export, and owl-stl-config.cmake finds again the libraries it links.
if(PROJECT_IS_TOP_LEVEL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
    install(TARGETS owl-stl EXPORT owl-stl-targets)
    if(OWL_STL_FILEINFO)
        install(TARGETS owl-stl-fileinfo EXPORT owl-stl-targets)
    endif()
    install(DIRECTORY include/stl TYPE INCLUDE)
    if(OWL_STL_TERM)
        install(TARGETS owl-stl-term-print EXPORT owl-stl-targets)
        install(DIRECTORY include/owl TYPE INCLUDE)
    endif()
    install(EXPORT owl-stl-targets
        NAMESPACE owl-stl::
        DESTINATION ${CMAKE_INSTALL_DATADIR}/owl-stl)
    configure_package_config_file(cmake/owl-stl-config.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_DATADIR}/owl-stl)
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config-version.cmake
        COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config-version.cmake
        DESTINATION ${CMAKE_INSTALL_DATADIR}/owl-stl)
endif()
