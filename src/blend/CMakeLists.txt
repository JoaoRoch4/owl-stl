# owl::blend: Blender's .blend files, read with neither Blender nor Qt (the
# user, 2026-12-26: "já faz o app e a STL entender o que é um arquivo .blend").
# The app takes it from source, as src/image.
#
# zstd, which they are compressed with since Blender 3.0, is the target
# zstd::libzstd: the app's own (owl3d's is the one inside libktx), or the
# machine's.
cmake_minimum_required(VERSION 3.25)

get_filename_component(owl_blend_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET zstd::libzstd)
    find_package(zstd CONFIG REQUIRED)
endif()
# Until zstd 1.5.6 there were only these two.
foreach(kind IN ITEMS shared static)
    if(NOT TARGET zstd::libzstd AND TARGET zstd::libzstd_${kind})
        add_library(zstd::libzstd ALIAS zstd::libzstd_${kind})
    endif()
endforeach()
# Before that, gzip.
find_package(ZLIB)
option(OWL_BLEND_GZIP "owl::blend opens files from before Blender 3.0, with zlib"
    ${ZLIB_FOUND})

add_library(owl-blend STATIC unpack.cpp file.cpp blendfile.cpp
    cornernormals.cpp meshreader.cpp nodes.cpp blendscene.cpp)
add_library(owl::blend ALIAS owl-blend)
set_target_properties(owl-blend PROPERTIES EXPORT_NAME blend)
target_compile_features(owl-blend PUBLIC cxx_std_23)
target_include_directories(owl-blend PUBLIC
    $<BUILD_INTERFACE:${owl_blend_root}/include>)
target_link_libraries(owl-blend PRIVATE zstd::libzstd)
target_compile_definitions(owl-blend PRIVATE
    OWL_BLEND_GZIP=$<BOOL:${OWL_BLEND_GZIP}>)
if(OWL_BLEND_GZIP)
    target_link_libraries(owl-blend PRIVATE ZLIB::ZLIB)
endif()
target_compile_options(owl-blend PRIVATE
    "$<$<AND:$<NOT:$<CONFIG:Debug>>,$<CXX_COMPILER_ID:Clang,AppleClang,GNU>>:-O3;-fno-function-sections;-fno-data-sections>")
include(${owl_blend_root}/cmake/owlwarnings.cmake)
owl_warnings(owl-blend)
