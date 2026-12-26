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

# JPEG and PNG are always read; each of the others has its option, on by
# default, and its macro, always 0 or 1: an app that only reads its own
# textures needs two libraries, not eight (the user, 2026-12-26: "Usa o o
# libjpeg e libpng"). One switched on and not found stops the configure.
foreach(format IN ITEMS GIF WEBP AVIF JXL RAW SVG)
    option(OWL_IMAGE_${format} "owl::image reads ${format}" ON)
    set(owl_image_${format} 0)
    if(OWL_IMAGE_${format})
        set(owl_image_${format} 1)
    endif()
endforeach()

# The other way round: EXR is off by default, since what an app shows has no
# use for it (it is what textures are made from). Without it ExrImg only
# returns an Error.
option(OWL_IMAGE_EXR "owl::image reads and writes EXR (OpenEXR)" OFF)

add_library(owl-image STATIC
    orientation.cpp
    scale.cpp
    open.cpp
    animation.cpp
    jpeg.cpp
    png.cpp
    pngwrite.cpp
    exr.cpp
    exrprocessing.cpp)
add_library(owl::image ALIAS owl-image)
set_target_properties(owl-image PROPERTIES
    EXPORT_NAME image
    # A property of our own, read by the app: get_target_property(...
    # owl::image OWL_VERSION).
    OWL_VERSION "${owl_image_version}")
target_compile_features(owl-image PUBLIC cxx_std_23)
target_include_directories(owl-image PUBLIC
    $<BUILD_INTERFACE:${owl_image_root}/include>)
foreach(format IN ITEMS GIF WEBP AVIF JXL RAW SVG)
    target_compile_definitions(owl-image PRIVATE
        OWL_IMAGE_${format}=${owl_image_${format}})
endforeach()

target_compile_definitions(owl-image PRIVATE
    OWL_IMAGE_EXR=$<BOOL:${OWL_IMAGE_EXR}>)

# Each format's library, with its SIMD: libjpeg-turbo (CMake's FindJPEG),
# libpng, giflib (CMake's FindGIF), libwebp with its demuxer and animation
# decoder, libavif with dav1d, LibRaw (thread-safe), lunasvg (SVG, on
# plutovg) and libjxl, which
# ships no CMake package: through pkg-config, static, with what its .pc files
# list privately (highway, brotli, lcms2).
find_package(JPEG REQUIRED)
find_package(PNG REQUIRED)
target_link_libraries(owl-image PRIVATE JPEG::JPEG PNG::PNG)
if(OWL_IMAGE_EXR)
    find_package(OpenEXR CONFIG REQUIRED)
    target_link_libraries(owl-image PRIVATE OpenEXR::OpenEXR)
endif()
if(OWL_IMAGE_GIF)
    find_package(GIF REQUIRED)
    target_sources(owl-image PRIVATE gif.cpp)
    target_link_libraries(owl-image PRIVATE GIF::GIF)
endif()
if(OWL_IMAGE_WEBP)
    find_package(WebP CONFIG REQUIRED)
    target_sources(owl-image PRIVATE webp.cpp)
    target_link_libraries(owl-image PRIVATE WebP::webp WebP::webpdemux)
endif()
if(OWL_IMAGE_AVIF)
    find_package(libavif CONFIG REQUIRED)
    target_sources(owl-image PRIVATE avif.cpp)
    target_link_libraries(owl-image PRIVATE avif)
endif()
if(OWL_IMAGE_RAW)
    find_package(libraw CONFIG REQUIRED)
    target_sources(owl-image PRIVATE raw.cpp)
    target_link_libraries(owl-image PRIVATE libraw::raw_r)
endif()
if(OWL_IMAGE_SVG)
    find_package(lunasvg CONFIG REQUIRED)
    target_sources(owl-image PRIVATE svg.cpp)
    target_link_libraries(owl-image PRIVATE lunasvg::lunasvg)
endif()
if(OWL_IMAGE_JXL)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(OWL_JXL REQUIRED libjxl libjxl_threads)
    target_sources(owl-image PRIVATE jxl.cpp)
    target_link_libraries(owl-image PRIVATE ${OWL_JXL_STATIC_LIBRARIES})
    target_include_directories(owl-image PRIVATE ${OWL_JXL_STATIC_INCLUDE_DIRS})
    target_compile_options(owl-image PRIVATE ${OWL_JXL_STATIC_CFLAGS_OTHER})
    # PUBLIC: owl-image is static, so libjxl's -l flags reach the link of
    # whoever links it, and the folder they are in must too.
    target_link_directories(owl-image PUBLIC ${OWL_JXL_STATIC_LIBRARY_DIRS})
endif()

# owl's compiled code goes at -O3, for speed (owl-stl's CLAUDE.md), in an
# app's build too: decoding is where the viewer spends its time. The
# warnings are owl's own, wherever it is built.
target_compile_options(owl-image PRIVATE
    "$<$<AND:$<NOT:$<CONFIG:Debug>>,$<CXX_COMPILER_ID:Clang,AppleClang,GNU>>:-O3;-fno-function-sections;-fno-data-sections>")
include(${owl_image_root}/cmake/owlwarnings.cmake)
owl_warnings(owl-image)
