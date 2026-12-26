# owl::bake: a glTF made a .owl3, and pictures made KTX2, with no Qt (the user,
# 2026-12-26). For a computer: an app only carries what this makes. It needs
# owl::model, owl::image (with OWL_IMAGE_EXR for EXR) and owl::texture, made
# first, and reflect-cpp for glTF's JSON.
cmake_minimum_required(VERSION 3.25)

get_filename_component(owl_bake_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

foreach(needed IN ITEMS owl::owl owl::blend owl::model owl::image owl::texture)
    if(NOT TARGET ${needed})
        message(FATAL_ERROR "owl::bake needs ${needed}: make it first")
    endif()
endforeach()
find_package(reflectcpp CONFIG REQUIRED)

add_library(owl-bake STATIC
    files.cpp gltf.cpp bake.cpp pictures.cpp maker.cpp
    scenemaker.cpp blendfiles.cpp)
add_library(owl::bake ALIAS owl-bake)
set_target_properties(owl-bake PROPERTIES EXPORT_NAME bake)
target_compile_features(owl-bake PUBLIC cxx_std_23)
target_include_directories(owl-bake PUBLIC
    $<BUILD_INTERFACE:${owl_bake_root}/include>)
target_link_libraries(owl-bake PUBLIC owl::blend owl::model owl::image owl::texture
    PRIVATE owl::owl reflectcpp::reflectcpp)
target_compile_options(owl-bake PRIVATE
    "$<$<AND:$<NOT:$<CONFIG:Debug>>,$<CXX_COMPILER_ID:Clang,AppleClang,GNU>>:-O3;-fno-function-sections;-fno-data-sections>")
include(${owl_bake_root}/cmake/owlwarnings.cmake)
owl_warnings(owl-bake)
