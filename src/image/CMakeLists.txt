# owl::image: pictures decoded by each format's own library, compiled with
# SIMD, with no Qt (the user, 2026-12-15: "o código que depende de lib png,
# lib jpeg, libxml, você deixa na STL", "não usa os decodificadores do Qt,
# usa os externos com SIMD de compilação"). Headers in include/owl/image/,
# namespace owl::image.
#
# It never comes through vcpkg: the libraries are the app's, from its own
# vcpkg manifest (so its triplet's flags and SIMD reach them), and an app
# takes this folder from source, at the same commit as its port's REF:
#   FetchContent_Declare(owlimage ... SOURCE_SUBDIR src/image)
# owl-stl itself builds it with -DOWL_IMAGE=ON (off by default), with the
# libraries from a vcpkg toolchain or the system.
cmake_minimum_required(VERSION 3.25)

# ABSOLUTE, not cmake_path NORMALIZE: that keeps a trailing slash, and the
# comparison with CMAKE_SOURCE_DIR below would never match.
get_filename_component(owl_image_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# The package's version, read from the root's project(): the app compares it
# with the one vcpkg gave (find_package(owl)).
file(STRINGS "${owl_image_root}/CMakeLists.txt" owl_image_project
    REGEX "^project\\(owl VERSION ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" owl_image_version
    "${owl_image_project}")

# libjpeg-turbo, through CMake's FindJPEG (vcpkg's port fills it in).
find_package(JPEG REQUIRED)

add_library(owl-image STATIC
    orientation.cpp
    scale.cpp
    open.cpp
    jpeg.cpp)
add_library(owl::image ALIAS owl-image)
set_target_properties(owl-image PROPERTIES
    EXPORT_NAME image
    # A property of our own, read by the app: get_target_property(...
    # owl::image OWL_VERSION).
    OWL_VERSION "${owl_image_version}")
target_compile_features(owl-image PUBLIC cxx_std_23)
target_include_directories(owl-image PUBLIC
    $<BUILD_INTERFACE:${owl_image_root}/include>)
target_link_libraries(owl-image PRIVATE JPEG::JPEG)

# owl's compiled code goes at -O3, for speed (owl-stl's CLAUDE.md), in an
# app's build too: decoding is where the viewer spends its time. The
# warnings are owl's own, wherever it is built.
target_compile_options(owl-image PRIVATE
    "$<$<AND:$<NOT:$<CONFIG:Debug>>,$<CXX_COMPILER_ID:Clang,AppleClang,GNU>>:-O3;-fno-function-sections;-fno-data-sections>"
    "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wsign-conversion;-Wold-style-cast;-Wnon-virtual-dtor>")
