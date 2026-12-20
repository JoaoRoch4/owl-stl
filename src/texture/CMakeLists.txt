# owl::texture: a picture as KTX2 (UASTC + RDO + zstd, the mip pyramid) and its
# levels transcoded to ASTC 4x4 or RGBA8, over the libktx (the user,
# 2026-12-18: "UASTC + zstd"). Like owl::image it is taken from owl-stl's
# source by the app (FetchContent ... SOURCE_SUBDIR src/texture), with the ktx
# of the app's vcpkg manifest; it needs owl::image (the pixels and the
# downscaler) and owl::gl (GlCompression), which the app makes first.
cmake_minimum_required(VERSION 3.25)

get_filename_component(owl_texture_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

file(STRINGS "${owl_texture_root}/CMakeLists.txt" owl_texture_project
    REGEX "^project\\(owl VERSION ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" owl_texture_version
    "${owl_texture_project}")

# KTX::ktx asks for c_std_11 (INTERFACE_COMPILE_FEATURES): a C++-only project
# has to know C for CMake to check it.
enable_language(C)
find_package(Ktx CONFIG REQUIRED)
if(NOT TARGET owl::image OR NOT TARGET owl::gl)
    message(FATAL_ERROR "owl::texture needs owl::image and owl::gl: make "
        "src/image and src/external/vkl (OWL_GL) first")
endif()

add_library(owl-texture STATIC ktx.cpp decode.cpp glcompression.cpp)
add_library(owl::texture ALIAS owl-texture)
set_target_properties(owl-texture PROPERTIES
    EXPORT_NAME texture
    OWL_VERSION "${owl_texture_version}")
target_compile_features(owl-texture PUBLIC cxx_std_23)
target_include_directories(owl-texture PUBLIC
    $<BUILD_INTERFACE:${owl_texture_root}/include>)
# owl::gl for GlCompression's header (the vkg's formats and supports()).
target_link_libraries(owl-texture PUBLIC owl::image owl::gl PRIVATE KTX::ktx)
target_compile_options(owl-texture PRIVATE
    "$<$<AND:$<NOT:$<CONFIG:Debug>>,$<CXX_COMPILER_ID:Clang,AppleClang,GNU>>:-O3;-fno-function-sections;-fno-data-sections>"
    "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wsign-conversion;-Wold-style-cast;-Wnon-virtual-dtor>")
