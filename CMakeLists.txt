# owl: the library of the OwlView, maestro-build and the apps to come, in one
# namespace, ::owl (the user, 2026-12-12: "tira esse namespace stl e deixa só
# o owl", "porque ficou três namespaces redundantes aí, owl-stl também": the
# namespace, the CMake package and its targets are all owl now; the
# repository keeps its name, JoaoRoch4/owl-stl).
#
# owl::owl (libowl.a: owl::log and owl::async, with owl::HDelegate, owl::HTalk
# and the other templates in its headers; the user, 2026-12-07: "faz dentro do repo do owl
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
project(owl VERSION 0.43.0 LANGUAGES CXX)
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
option(OWL_QT_UI
    "Owl.Style and Owl.Controls: the QML windows and controls (src/external/qt/ui), needs Qt Quick" OFF)
option(OWL_VKL
    "owl::vk, owl::gl and owl::glesk: Upper-Level-Vulkan's vkl, vkg and glesk (src/external/vkl)" OFF)
option(OWL_SDL
    "owl::sdl: windows, events and GLES/Vulkan surfaces on SDL3 (src/external/sdl)" OFF)
option(OWL_IMAGE
    "owl::image: picture decoders on libjpeg-turbo and friends (src/image)" OFF)
option(OWL_TEXTURE
    "owl::texture: KTX2 files and GPU levels on the libktx (src/texture); needs OWL_IMAGE and OWL_VKL" OFF)

option(OWL_BLEND
    "owl::blend: Blender's .blend files (src/blend), on zstd and zlib" OFF)
option(OWL_MODEL
    "owl::model: a model in one .owl3 file (src/model); needs OWL_VKL" OFF)
option(OWL_BAKE
    "owl::bake: .blend and glTF made .owl3, and pictures KTX2 (src/bake), on reflect-cpp; needs OWL_BLEND, OWL_MODEL, OWL_IMAGE and OWL_TEXTURE" OFF)
option(OWL_ASSETS
    "owl-assets and owl-textures, owl::bake on the command line (tools/assets)" OFF)

option(OWL_KTX2_VIEW
    "owl-ktx2-view, a window that shows KTX2 files (tools/ktx2-view); needs OWL_TEXTURE and OWL_QT_UI" OFF)

include(cmake/owlwarnings.cmake)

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

# What is no template or constexpr is compiled once, in src/, and not in every
# file that includes the header (the user, 2026-12-22: "no owlstl cria mais
# arquivos cpp para compiliar na lib do que so header").
add_library(owl STATIC src/log/logger.cpp src/async/worker.cpp
    src/async/mutex.cpp src/async/registry.cpp src/async/watchdog.cpp)
add_library(owl::owl ALIAS owl)
# owl::async::process opens programs by posix_spawn, which only Linux and
# Android have here (MinGW has none).
if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Android)$")
    target_sources(owl PRIVATE src/async/process.cpp)
endif()
target_compile_features(owl PUBLIC cxx_std_23)
target_include_directories(owl PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
owl_speed(owl)

# owl::log's headers and owl::async's locks compiled on their own, with their
# values checked (and clangd's flags for them): only when this is the project
# being built.
if(PROJECT_IS_TOP_LEVEL)
    add_library(owl-log-headers OBJECT src/log/headers.cpp
        src/async/headers.cpp src/str/headers.cpp)
    target_link_libraries(owl-log-headers PRIVATE owl)
    owl_warnings(owl)
    owl_warnings(owl-log-headers)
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

# Owl.Style and Owl.Controls, the QML an app of the user's starts from (the
# user, 2026-12-25: "Os genéricos do app você coloca na STL"). Needs Qt Quick.
if(OWL_QT_UI)
    add_subdirectory(src/external/qt/ui)
endif()

# owl::vk, owl::gl (the user, 2026-12-15: "Owl::vk e owl::gl") and owl::glesk: fetched
# from Upper-Level-Vulkan only when asked, never installed (apps take
# src/external/vkl from source, like src/external/qt).
if(OWL_VKL)
    add_subdirectory(src/external/vkl)
endif()

# owl::sdl (the user, 2026-12-23: "você vai ter que ampliar a STL com as
# funções do SDL3"): SDL3 is fetched only when asked and the app has none;
# never installed (apps take src/external/sdl from source, like the vkl).
if(OWL_SDL)
    add_subdirectory(src/external/sdl)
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

# owl::blend (the user, 2026-12-26: "já faz o app e a STL entender o que é um
# arquivo .blend"): built from source by the app like src/image; never
# installed.
if(OWL_BLEND)
    add_subdirectory(src/blend)
endif()

# owl::model and owl::bake (the user, 2026-12-26: "reescreve sem a biblioteca do
# Qt ... eu queria que ficasse dentro da STL"): a model's file, for an app, and
# what makes it, for a computer. Built from source by the app like src/image;
# never installed.
if(OWL_MODEL)
    if(NOT OWL_VKL)
        message(FATAL_ERROR "OWL_MODEL needs OWL_VKL (owl::pbr's vertices)")
    endif()
    add_subdirectory(src/model)
endif()
if(OWL_BAKE)
    if(NOT OWL_BLEND OR NOT OWL_MODEL OR NOT OWL_IMAGE OR NOT OWL_TEXTURE)
        message(FATAL_ERROR
            "OWL_BAKE needs OWL_BLEND, OWL_MODEL, OWL_IMAGE and OWL_TEXTURE")
    endif()
    add_subdirectory(src/bake)
endif()
if(OWL_ASSETS)
    if(NOT OWL_BAKE)
        message(FATAL_ERROR "OWL_ASSETS needs OWL_BAKE")
    endif()
    add_subdirectory(tools/assets)
endif()

if(OWL_KTX2_VIEW)
    add_subdirectory(tools/ktx2-view)
endif()

if(OWL_TERM)
    # termcolor's port installs its CMake package one folder too deep
    # (share/termcolor/termcolor/), so its header is found directly, as
    # maestro-build does.
    find_path(OWL_TERMCOLOR_INCLUDE termcolor/termcolor.hpp REQUIRED)
    add_library(owl-term-print STATIC
        src/term/layout.cpp src/term/logsink.cpp src/term/terminal.cpp)
    add_library(owl::term-print ALIAS owl-term-print)
    set_target_properties(owl-term-print PROPERTIES EXPORT_NAME term-print)
    target_compile_features(owl-term-print PUBLIC cxx_std_23)
    target_include_directories(owl-term-print PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${OWL_TERMCOLOR_INCLUDE}>
        $<INSTALL_INTERFACE:include>)
    target_link_libraries(owl-term-print PUBLIC owl)
    owl_speed(owl-term-print)
    # Every owl::term header compiled on its own, once, with the values it
    # pins checked (and clangd's flags for the headers): only when this is
    # the project being built.
    if(PROJECT_IS_TOP_LEVEL)
        add_library(owl-term-headers OBJECT src/term/headers.cpp)
        target_link_libraries(owl-term-headers PRIVATE owl-term-print)
        owl_warnings(owl-term-print)
        owl_warnings(owl-term-headers)
    endif()
endif()

# Installed only as a project of its own (vcpkg); inside another project's
# build it is a part of the tree. owl::fileinfo goes into the same
# export, and owl-config.cmake finds again the libraries it links.
# owl::serial (the user, 2026-12-12: "uma lib proprietaria", "Usa binario em
# vez de json"): templates on reflect-cpp's MessagePack in the headers, and
# what isn't a template (the atomic write, the errno helpers) compiled once
# into libowl-serial.a (libowl.a until 0.22.0, when owl::owl took the name; the
# user, 2026-12-12: "compila o owlstl para um .a").
if(OWL_SERIAL)
    find_package(reflectcpp CONFIG REQUIRED)
    add_library(owl-serial STATIC src/serial/serial.cpp)
    add_library(owl::serial ALIAS owl-serial)
    set_target_properties(owl-serial PROPERTIES
        EXPORT_NAME serial)
    target_compile_features(owl-serial PUBLIC cxx_std_23)
    target_include_directories(owl-serial PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>)
    target_link_libraries(owl-serial PUBLIC reflectcpp::reflectcpp)
    owl_speed(owl-serial)
    if(PROJECT_IS_TOP_LEVEL)
        owl_warnings(owl-serial)
    endif()
    # Every owl::serial header compiled on its own, with the warnings: only
    # when this is the project being built.
    if(PROJECT_IS_TOP_LEVEL)
        add_library(owl-serial-headers OBJECT src/serial/headers.cpp)
        target_link_libraries(owl-serial-headers PRIVATE owl-serial)
        owl_warnings(owl-serial-headers)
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
    # owl::qt-core's and owl::qt-log's headers have no library in the package
    # (apps build them from source); the header-only async/ is installed.
    set(owl_excluded REGEX "external/qt/(core|log)" EXCLUDE)
    # owl/vk, owl/gl and owl/glesk name vkl's headers, which no package has.
    list(APPEND owl_excluded PATTERN vk EXCLUDE PATTERN gl EXCLUDE
        PATTERN glesk EXCLUDE PATTERN model EXCLUDE PATTERN bake EXCLUDE)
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
        COMPATIBILITY SameMinorVersion)
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/owl-config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/owl-config-version.cmake
        DESTINATION ${CMAKE_INSTALL_DATADIR}/owl)
endif()
