# owl: the library of the OwlView, maestro-build and the apps to come, in one
# namespace, ::owl (the user, 2026-12-12: "tira esse namespace stl e deixa só
# o owl", "porque ficou três namespaces redundantes aí, owl-stl também": the
# namespace, the CMake package and its targets are all owl now; the
# repository keeps its name, JoaoRoch4/owl-stl).
#
# owl::owl, headers only (the user, 2026-12-07: "faz dentro do repo do owl
# mesmo como um pacote"): HDelegate (a call kept without the heap), HTalk
# (signals and slots on it) and HJni (Java and Kotlin from C++, on <jni.h>
# alone). Nothing of Qt's: maestro-build, which has no Qt, uses it too.
#
# Its home is this repository (the user, 2026-12-12: "a stl agora é aqui",
# "o pacote também é aqui agora"). The OwlView and maestro-build take it
# through vcpkg: the overlay port in their ports/ downloads a commit of this
# repository and installs it (find_package(owl CONFIG REQUIRED); the
# OwlView's port still has the names from before the rename, owl-stl). The
# version is the package's, apart from the app's VERSION, and the same as the
# port's: raise it when a header changes, so vcpkg's binary cache knows the
# new one.
#
# owl::fileinfo (src/fileinfo/, the user, 2026-12-08: "faz na owl-stl para
# ser útil em outros apps no futuro, tipo o terminal e editor de texto e
# IDE") is apart and off by default (OWL_FILEINFO): it reads files with
# FFmpeg, TagLib and Exiv2, which a user of owl::owl alone, as
# maestro-build, must never pull in.
#
# owl::term (the user, 2026-12-12: maestro's terminal interface as a template
# library, "coloca em owl::term::ui e term::print", "e ::print::color") is
# apart and off by default too (OWL_TERM): owl::term-print, the colors and
# lines of a terminal stream on vcpkg's termcolor (credited in NOTICE).
cmake_minimum_required(VERSION 3.21)
project(owl VERSION 0.21.0 LANGUAGES CXX)
# For clangd (build/compile_commands.json).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(OWL_FILEINFO
    "owl::fileinfo: what a file holds, read by FFmpeg, TagLib and Exiv2" OFF)
option(OWL_FFMPEG "owl::fileinfo reads with FFmpeg" ON)
option(OWL_TAGLIB "owl::fileinfo reads with TagLib" ON)
option(OWL_EXIV2 "owl::fileinfo reads with Exiv2" ON)
option(OWL_FILEINFO_TOOLS
    "owl::fileinfo's owl-fileinfo-dump, to check the readers on real files" OFF)
option(OWL_TERM
    "owl::term-print: owl::term's terminal colors and lines, on termcolor" OFF)
option(OWL_SERIAL
    "owl::serial: structs to MessagePack and files, on reflect-cpp" OFF)
option(OWL_QT
    "owl::qt-core: the Qt part that compiles (src/external/qt), needs Qt 6" OFF)
option(OWL_VKL
    "owl::vk and owl::gl: Upper-Level-Vulkan's vkl and vkg (src/external/vkl)" OFF)
option(OWL_IMAGE
    "owl::image: picture decoders on libjpeg-turbo and friends (src/image)" OFF)
option(OWL_TEXTURE
    "owl::texture: KTX2 files and GPU levels on the libktx (src/texture); needs OWL_IMAGE and OWL_VKL" OFF)

# owl_speed(<target>): the library's own compiled code at -O3, for speed
# only, size no concern (the user, 2026-12-12: "liga a otimizaçao maxima 03
# sem preservar espaço"), in every build but Debug, whatever the consumer's
# build type or vcpkg's triplet asks: the -O3 comes after theirs on the line,
# and the last -O wins. Out goes what only saves size: -ffunction-sections
# and -fdata-sections (the NDK's toolchain adds them, so the app's
# --gc-sections can drop code), which also keeps each function where the
# optimizer laid it out. MSVC has no such flags (/O2 is its fastest).
function(owl_speed target)
    target_compile_options(${target} PRIVATE
        "$<$<AND:$<NOT:$<CONFIG:Debug>>,$<CXX_COMPILER_ID:Clang,AppleClang,GNU>>:-O3;-fno-function-sections;-fno-data-sections>")
endfunction()

add_library(owl INTERFACE)
add_library(owl::owl ALIAS owl)
target_compile_features(owl INTERFACE cxx_std_23)
target_include_directories(owl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)

# owl::log's headers compiled on their own, with their values checked (and
# clangd's flags for them): only when this is the project being built.
if(PROJECT_IS_TOP_LEVEL)
    add_library(owl-log-headers OBJECT src/log/headers.cpp)
    target_link_libraries(owl-log-headers PRIVATE owl)
    set(owl_log_warnings -Wall -Wextra -Wpedantic -Wconversion
        -Wsign-conversion -Wold-style-cast)
    target_compile_options(owl-log-headers PRIVATE
        "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:${owl_log_warnings}>")
endif()

if(OWL_FILEINFO)
    add_subdirectory(src/fileinfo)
endif()

# owl::qt-core (the user, 2026-12-14: "A owl-stl que ja existe", "Ja tem a
# pasta external/qt"): the only place this build looks for Qt, and only when
# asked. Apps take src/external/qt from source instead (its CMakeLists.txt
# says why), so it is never installed.
if(OWL_QT)
    add_subdirectory(src/external/qt)
endif()

# owl::vk and owl::gl (the user, 2026-12-15: "Owl::vk e owl::gl"): fetched
# from Upper-Level-Vulkan only when asked, never installed (apps take
# src/external/vkl from source, like src/external/qt).
if(OWL_VKL)
    add_subdirectory(src/external/vkl)
endif()

# owl::image (the user, 2026-12-15: "o código que depende de lib png, lib
# jpeg ... você deixa na STL"): the decoders, built from source by the app
# like src/external/qt, with the app's libraries; never installed.
if(OWL_IMAGE)
    add_subdirectory(src/image)
endif()

# owl::texture (the user, 2026-12-18: "UASTC + zstd"; 2026-12-20: KtxImg,
# KtxTex, owl::GlCompression and owl::decode): the thumbnails' KTX2 files and
# their levels for the GPU, built from source by the app like src/image, with
# the app's ktx; never installed.
if(OWL_TEXTURE)
    if(NOT OWL_IMAGE OR NOT OWL_VKL)
        message(FATAL_ERROR "OWL_TEXTURE needs OWL_IMAGE and OWL_VKL (owl::gl)")
    endif()
    add_subdirectory(src/texture)
endif()

if(OWL_TERM)
    # termcolor's port installs its CMake package one folder too deep
    # (share/termcolor/termcolor/), so its header is found directly, as
    # maestro-build does.
    find_path(OWL_TERMCOLOR_INCLUDE termcolor/termcolor.hpp REQUIRED)
    add_library(owl-term-print INTERFACE)
    add_library(owl::term-print ALIAS owl-term-print)
    set_target_properties(owl-term-print PROPERTIES EXPORT_NAME term-print)
    target_compile_features(owl-term-print INTERFACE cxx_std_23)
    target_include_directories(owl-term-print INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${OWL_TERMCOLOR_INCLUDE}>
        $<INSTALL_INTERFACE:include>)
    # Every owl::term header compiled on its own, once, with the values it
    # pins checked (and clangd's flags for the headers): only when this is
    # the project being built.
    if(PROJECT_IS_TOP_LEVEL)
        add_library(owl-term-headers OBJECT src/term/headers.cpp)
        target_link_libraries(owl-term-headers PRIVATE owl-term-print)
    endif()
endif()

# Installed only as a project of its own (vcpkg); inside another project's
# build it is a part of the tree. owl::fileinfo goes into the same
# export, and owl-config.cmake finds again the libraries it links.
# owl::serial (the user, 2026-12-12: "uma lib proprietaria", "Usa binario em
# vez de json"): templates on reflect-cpp's MessagePack in the headers, and
# what isn't a template (the atomic write, the errno helpers) compiled once
# into libowl.a (the user, 2026-12-12: "compila o owlstl para um .a").
if(OWL_SERIAL)
    find_package(reflectcpp CONFIG REQUIRED)
    add_library(owl-serial STATIC src/serial/serial.cpp)
    add_library(owl::serial ALIAS owl-serial)
    set_target_properties(owl-serial PROPERTIES
        EXPORT_NAME serial
        OUTPUT_NAME owl)
    target_compile_features(owl-serial PUBLIC cxx_std_23)
    target_include_directories(owl-serial PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>)
    target_link_libraries(owl-serial PUBLIC reflectcpp::reflectcpp)
    owl_speed(owl-serial)
    if(PROJECT_IS_TOP_LEVEL)
        target_compile_options(owl-serial PRIVATE
            "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wsign-conversion;-Wold-style-cast>")
    endif()
    # Every owl::serial header compiled on its own, with the warnings: only
    # when this is the project being built.
    if(PROJECT_IS_TOP_LEVEL)
        add_library(owl-serial-headers OBJECT src/serial/headers.cpp)
        target_link_libraries(owl-serial-headers PRIVATE owl-serial)
        target_compile_options(owl-serial-headers PRIVATE
            "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:${owl_log_warnings}>")
    endif()
endif()

if(PROJECT_IS_TOP_LEVEL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
    install(TARGETS owl EXPORT owl-targets)
    if(OWL_FILEINFO)
        install(TARGETS owl-fileinfo EXPORT owl-targets)
    endif()
    # owl::term's headers need termcolor, and owl::serial's reflect-cpp:
    # each only in a package built with it.
    # owl::qt-core's headers have no library in the package (apps build it
    # from source): only the header-only log/ is installed.
    set(owl_excluded REGEX "external/qt/core" EXCLUDE)
    # owl/vk and owl/gl name vkl's headers, which no package has.
    list(APPEND owl_excluded PATTERN vk EXCLUDE PATTERN gl EXCLUDE)
    if(OWL_TERM)
        install(TARGETS owl-term-print EXPORT owl-targets)
    else()
        list(APPEND owl_excluded PATTERN term EXCLUDE)
    endif()
    if(OWL_SERIAL)
        install(TARGETS owl-serial EXPORT owl-targets)
    else()
        list(APPEND owl_excluded PATTERN serial EXCLUDE)
    endif()
    install(DIRECTORY include/owl TYPE INCLUDE ${owl_excluded})
    install(EXPORT owl-targets
        NAMESPACE owl::
        DESTINATION ${CMAKE_INSTALL_DATADIR}/owl)
    configure_package_config_file(cmake/owl-config.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/owl-config.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_DATADIR}/owl)
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/owl-config-version.cmake
        COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/owl-config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/owl-config-version.cmake
        DESTINATION ${CMAKE_INSTALL_DATADIR}/owl)
endif()
