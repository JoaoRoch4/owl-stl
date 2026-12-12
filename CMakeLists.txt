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
cmake_minimum_required(VERSION 3.21)
project(owl-stl VERSION 0.4.0 LANGUAGES CXX)
# For clangd (build/compile_commands.json).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(OWL_STL_FILEINFO
    "owl-stl::fileinfo: what a file holds, read by FFmpeg, TagLib and Exiv2" OFF)
option(OWL_STL_FFMPEG "owl-stl::fileinfo reads with FFmpeg" ON)
option(OWL_STL_TAGLIB "owl-stl::fileinfo reads with TagLib" ON)
option(OWL_STL_EXIV2 "owl-stl::fileinfo reads with Exiv2" ON)
option(OWL_STL_FILEINFO_TOOLS
    "owl-stl::fileinfo's owl-fileinfo-dump, to check the readers on real files" OFF)

add_library(owl-stl INTERFACE)
add_library(owl-stl::owl-stl ALIAS owl-stl)
target_compile_features(owl-stl INTERFACE cxx_std_23)
target_include_directories(owl-stl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)

if(OWL_STL_FILEINFO)
    add_subdirectory(src/fileinfo)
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
