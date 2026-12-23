# owl::sdl: windows, events, GLES and Vulkan surfaces, pictures and the
# desktop, over SDL3 (libowl-sdl.a; the user, 2026-12-23: "você vai ter que
# ampliar a STL com as funções do SDL3"). Headers in include/owl/sdl/.
#
# Like owl::qt-core it never comes through vcpkg, so an app takes this folder
# from source, at the same commit as the rest of its owl-stl:
#   FetchContent_Declare(owlsdl ... SOURCE_SUBDIR src/external/sdl)
# and owl-stl itself builds it with -DOWL_SDL=ON (off by default).
#
# An SDL3 the app already has (a target SDL3::SDL3, or SDL3::SDL3-static) is the
# one used; else the commit below is fetched and built as a static library. A
# local checkout: -DFETCHCONTENT_SOURCE_DIR_SDL3=<path>. On Linux it needs the
# headers of Wayland (libwayland-dev, libxkbcommon-dev, libegl-dev) or all of
# X11's.
cmake_minimum_required(VERSION 3.25)

# ABSOLUTE, not cmake_path NORMALIZE: that keeps a trailing slash.
get_filename_component(owl_sdl_root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

file(STRINGS "${owl_sdl_root}/CMakeLists.txt" owl_sdl_project
    REGEX "^project\\(owl VERSION ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" owl_sdl_version
    "${owl_sdl_project}")
project(owl-sdl VERSION ${owl_sdl_version} LANGUAGES C CXX)

if(NOT TARGET owl::owl)
    add_subdirectory(${owl_sdl_root} ${CMAKE_CURRENT_BINARY_DIR}/owl)
endif()

# 3.5.0, a development version: 3.4 brought SDL_LoadSurface and SDL_SavePNG
# (owl/sdl/picture.h), and this one reads JPEG too.
set(OWL_SDL3_COMMIT bd9f6ca9ff0e9509f49980fc1b70837f54b6f244 CACHE STRING
    "SDL3 commit for owl::sdl")

if(NOT TARGET SDL3::SDL3 AND NOT TARGET SDL3::SDL3-static)
    # Defaults, not FORCE: an app's own choice stays.
    set(SDL_SHARED OFF CACHE BOOL "Build SDL3 as a shared library")
    set(SDL_STATIC ON CACHE BOOL "Build SDL3 as a static library")
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "Build SDL3's test library")
    # SDL stops the configure when a window system is there only in part, so
    # X11 is asked for only with every library SDL wants of it.
    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT DEFINED SDL_X11)
        find_package(X11 QUIET)
        set(owl_sdl_x11 ON)
        foreach(part IN ITEMS Xcursor Xext Xfixes Xi Xrandr Xrender Xss Xtst)
            if(NOT X11_${part}_FOUND)
                set(owl_sdl_x11 OFF)
            endif()
        endforeach()
        set(SDL_X11 ${owl_sdl_x11} CACHE BOOL "SDL3: the X11 windows")
        message(STATUS "owl::sdl: X11 windows ${owl_sdl_x11}")
    endif()
    include(FetchContent)
    FetchContent_Declare(sdl3
        URL https://github.com/libsdl-org/SDL/archive/${OWL_SDL3_COMMIT}.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL
        SYSTEM)
    FetchContent_MakeAvailable(sdl3)
endif()

add_library(owl-sdl STATIC
    app.cpp
    desktop.cpp
    error.cpp
    event.cpp
    gles.cpp
    picture.cpp
    vulkan.cpp
    window.cpp)
add_library(owl::sdl ALIAS owl-sdl)
set_target_properties(owl-sdl PROPERTIES
    EXPORT_NAME sdl
    OWL_VERSION "${owl_sdl_version}"
    POSITION_INDEPENDENT_CODE ON)
target_compile_features(owl-sdl PUBLIC cxx_std_23)
target_include_directories(owl-sdl PUBLIC
    "$<BUILD_INTERFACE:${owl_sdl_root}/include>")
if(TARGET SDL3::SDL3)
    set(owl_sdl3 SDL3::SDL3)
else()
    set(owl_sdl3 SDL3::SDL3-static)
endif()
target_link_libraries(owl-sdl PUBLIC owl::owl ${owl_sdl3})

if(COMMAND owl_speed)
    owl_speed(owl-sdl)
endif()

if(CMAKE_SOURCE_DIR STREQUAL owl_sdl_root)
    owl_warnings(owl-sdl)
    # Each header on its own, with nothing before it.
    file(GLOB owl_sdl_headers CONFIGURE_DEPENDS headers/*.cpp)
    add_library(owl-sdl-headers OBJECT ${owl_sdl_headers})
    target_link_libraries(owl-sdl-headers PRIVATE owl-sdl)
    owl_warnings(owl-sdl-headers)
endif()
