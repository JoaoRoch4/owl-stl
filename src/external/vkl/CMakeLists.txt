# owl::vk and owl::gl: Upper-Level-Vulkan's libraries under owl's names (the
# user, 2026-12-15: "Coloca as bibliotecas do vlk ... como uma dependencia
# opcional de header", "Owl::vk e owl::gl"). owl::vk is vkl (Vulkan-Hpp, VMA,
# volk: libvkl.a), owl::gl is vkg (the vkpipe way on OpenGL ES 3.2:
# libvkg.a). Headers in include/owl/vk/ and include/owl/gl/, which alias the
# namespaces: owl::vk is ::vkl and owl::gl is ::vkg.
# owl::glesk (the user, 2026-12-22: "Da mesma forma que tem glk faça glesk") is
# glesk, a GLES context and a thread of its own over vkg (libglesk.a), in
# include/owl/glesk/.
#
# Like owl::qt-core it never comes through vcpkg (a port build can't fetch,
# and vkl fetches its own Vulkan-Headers, VMA, volk and stb), so an app takes
# this folder from source, at the same commit as its port's REF:
#   FetchContent_Declare(owlvkl ... SOURCE_SUBDIR src/external/vkl)
# and owl-stl itself builds it with -DOWL_VKL=ON (off by default).
#
# Upper-Level-Vulkan is a private repository: it is cloned with git, so the
# machine's git credentials apply (the anonymous archive URL answers 403).
# A local checkout instead: -DFETCHCONTENT_SOURCE_DIR_VKL=<path>.
cmake_minimum_required(VERSION 3.25)

# ABSOLUTE, not cmake_path NORMALIZE: that keeps a trailing slash, and the
# comparison with CMAKE_SOURCE_DIR below would never match.
get_filename_component(owl_vkl_root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

file(STRINGS "${owl_vkl_root}/CMakeLists.txt" owl_vkl_project
    REGEX "^project\\(owl VERSION ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" owl_vkl_version
    "${owl_vkl_project}")

# What to build of vkl. vkc (shader compilers, SPIRV-Tools) is heavy and only
# needed where shaders are compiled, so it is off unless asked.
option(OWL_VK "owl::vk: vkl, the Vulkan library (libvkl.a)" ON)
option(OWL_GL "owl::gl: vkg, the GLES 3.2 runtime (libvkg.a), needs GLES3/gl32.h" ON)
include(CMakeDependentOption)
cmake_dependent_option(OWL_GLESK
    "owl::glesk: glesk, a GLES context and GPU thread over vkg (libglesk.a), needs EGL"
    ON OWL_GL OFF)
option(OWL_VKC "vkl's vkc: shader files and compilers on SPIRV-Tools (libvkc.a)" OFF)

# The commit of Upper-Level-Vulkan these headers were written against.
# 3668bb6: vkqt, the vkl inside Qt (its own VKL_VKQT, off; needs OWL_VKC), and
# two builds of one shader at once no longer read a half-written .spv
# (2026-12-23).
# e5416f1: pbr, on Vulkan, OpenGL and OpenGL ES, and vkg's ASTC 8x8 textures
# (2026-12-26).
set(OWL_VKL_COMMIT e5416f1414b61d06f41c41f900147858a9fb2d36 CACHE STRING
    "Upper-Level-Vulkan commit for owl::vk, owl::gl and owl::glesk")

# vkl's threads and locks are owl::async's (the user, 2026-12-22: "Usar a stl
# no vkl"): it links owl::owl, and where there is none it fetches the owl-stl
# it was written against. An app that takes this folder alone gets the one of
# this checkout instead, so a program never holds two registries of threads.
if(NOT TARGET owl::owl)
    add_subdirectory(${owl_vkl_root} ${CMAKE_CURRENT_BINARY_DIR}/owl)
endif()

include(FetchContent)
# vkl's own switches: a library only, no test, no bench.
set(VKL_BUILD_TESTS OFF)
set(VKL_BUILD_BENCH OFF)
set(VKL_VKC ${OWL_VKC})
set(VKL_VKG ${OWL_GL})
if(NOT OWL_GLESK)
    set(VKL_GLESK OFF)
endif()   # else vkl's own default: on where it finds EGL and GLES (checked below)
FetchContent_Declare(vkl
    GIT_REPOSITORY https://github.com/JoaoRoch4/Upper-Level-Vulkan.git
    GIT_TAG ${OWL_VKL_COMMIT}
    GIT_SHALLOW FALSE)
FetchContent_MakeAvailable(vkl)

if(OWL_GL AND NOT TARGET vkl::vkg)
    message(FATAL_ERROR "owl::gl: vkl built no vkg (no GLES3/gl32.h found); "
        "pass -DOWL_GL=OFF or point CMAKE_PREFIX_PATH at the GLES headers")
endif()

if(OWL_GLESK AND NOT TARGET vkl::glesk)
    message(FATAL_ERROR "owl::glesk: vkl built no glesk (EGL or the GLES "
        "library not found); pass -DOWL_GLESK=OFF or point CMAKE_PREFIX_PATH "
        "at them")
endif()

# Each owl name is an interface over vkl's library, with owl's headers and the
# release they came with (get_target_property(... owl::vk OWL_VERSION)).
function(owl_vkl_target name library)
    add_library(owl-${name} INTERFACE)
    add_library(owl::${name} ALIAS owl-${name})
    set_target_properties(owl-${name} PROPERTIES
        EXPORT_NAME ${name}
        OWL_VERSION "${owl_vkl_version}")
    target_compile_features(owl-${name} INTERFACE cxx_std_23)
    target_include_directories(owl-${name} INTERFACE
        $<BUILD_INTERFACE:${owl_vkl_root}/include>)
    target_link_libraries(owl-${name} INTERFACE ${library})
endfunction()

if(OWL_VK)
    owl_vkl_target(vk vkl::vkl)
endif()
if(OWL_GL)
    owl_vkl_target(gl vkl::vkg)
    owl_vkl_target(pbr-gl vkl::pbr-gl)
endif()
if(OWL_VK AND OWL_VKC)
    owl_vkl_target(pbr-vulkan vkl::pbr-vulkan)
endif()
if(OWL_GLESK)
    owl_vkl_target(glesk vkl::glesk)
    target_link_libraries(owl-glesk INTERFACE owl::gl)   # its header includes owl/gl/gl.h
endif()

# Inside owl-stl's own build: each header compiled on its own.
if(owl_vkl_root STREQUAL CMAKE_SOURCE_DIR)
    foreach(name vk gl glesk)
        if(TARGET owl-${name})
            add_library(owl-${name}-header OBJECT ${name}/header.cpp)
            target_link_libraries(owl-${name}-header PRIVATE owl::${name})
            owl_warnings(owl-${name}-header)
        endif()
    endforeach()
    foreach(name gl vulkan)
        if(TARGET owl-pbr-${name})
            add_library(owl-pbr-${name}-header OBJECT pbr/${name}_header.cpp)
            target_link_libraries(owl-pbr-${name}-header PRIVATE owl::pbr-${name})
            owl_warnings(owl-pbr-${name}-header)
        endif()
    endforeach()
endif()
