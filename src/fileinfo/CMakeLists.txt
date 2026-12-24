# owl::fileinfo: what a file holds (owl::fileinfo), read by FFmpeg,
# TagLib and Exiv2, for the info windows of the OwlView and of other apps. A
# static library apart from the headers-only owl::owl, made only with
# OWL_FILEINFO (the package's CMakeLists.txt).
#
# Each library has its option and its macro, always 0 or 1 and
# PUBLIC, so the consumer's code can static_assert on them. One switched off
# gives std::nullopt for all it reads, and a warning here: off by mistake, a
# video would look like a file without metadata (the user, 2026-12-08: "uma
# verificação e aviso caso não estejam"). One switched on and not found stops
# the configure (REQUIRED): never off quietly. The libraries' headers stay
# inside this target (PRIVATE, SYSTEM): the public headers keep their types
# out.
#
# find_package(... GLOBAL): the libraries are PRIVATE, but a static library
# hands them to its consumer's link, in another directory, where an imported
# target made here must be seen.
cmake_minimum_required(VERSION 3.24)

add_library(owl-fileinfo STATIC
    libraries.cpp
    present.cpp
    classify.cpp
    file.cpp
    fileinfowindowmodel.cpp
    video/videoinfowindowmodel.cpp
    video/shot.cpp
    image/imageinfowindowmodel.cpp
    image/place.cpp
    # The one tag reader (owl/fileinfo/tags.h), and a GIF's XMP extension,
    # which no library reads; its TagLib and Exiv2 parts come below.
    tags.cpp
    image/gifxmp.h
    image/gifxmp.cpp
)

# A command-line dump of what the readers find, to check them on real files
# (owl-fileinfo-dump <file>); only with OWL_FILEINFO_TOOLS.
if(OWL_FILEINFO_TOOLS)
    add_executable(owl-fileinfo-dump ../../tools/fileinfo-dump.cpp)
    target_link_libraries(owl-fileinfo-dump PRIVATE owl-fileinfo)
endif()
add_library(owl::fileinfo ALIAS owl-fileinfo)
# At -O3 for speed, size no concern (owl_speed(), the package's CMakeLists.txt).
owl_speed(owl-fileinfo)
# Installed as owl::fileinfo too (the package's CMakeLists.txt).
set_target_properties(owl-fileinfo PROPERTIES EXPORT_NAME fileinfo)

# The public headers are the package's (include/owl/fileinfo/).
target_link_libraries(owl-fileinfo PUBLIC owl::owl)
target_compile_features(owl-fileinfo PUBLIC cxx_std_23)
# 0 or 1 now, not $<BOOL:…>: the export would carry the expression itself,
# and a consumer reading the target's definitions (the OwlView's
# cmake/owlstl.cmake) would find no OWL_FFMPEG=1.
foreach(lib IN ITEMS FFMPEG TAGLIB EXIV2)
    set(owl_${lib}_value 0)
    if(OWL_${lib})
        set(owl_${lib}_value 1)
    endif()
endforeach()
target_compile_definitions(owl-fileinfo PUBLIC
    OWL_FFMPEG=${owl_FFMPEG_value}
    OWL_TAGLIB=${owl_TAGLIB_value}
    OWL_EXIV2=${owl_EXIV2_value})

# The user's flags for this code (PROMPT_CLAUDE_CODE.md), and -Werror=undef:
# a misspelt #if OWL_FFMEPG stops the build instead of dropping its block.
include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/owlwarnings.cmake)
owl_warnings(owl-fileinfo)
target_compile_options(owl-fileinfo PRIVATE
    "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Werror=undef>")

if(OWL_FFMPEG)
    # By pkg-config, and only the three parts this reads with: vcpkg's
    # FindFFMPEG links the dependencies of every part built, and avdevice's
    # Android camera wants camera2ndk, which only Android's /system has (the
    # configure failed on Termux, 2026-12-08). vcpkg's .pc files list a
    # static build's own dependencies (vpx, opus...) in Libs:, and the same
    # call finds a system's FFmpeg (a terminal on Fedora). At least FFmpeg
    # 6.1 (codecpar->coded_side_data): avformat 60.16, avcodec 60.31, avutil
    # 58.29.
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(owl_libav REQUIRED IMPORTED_TARGET GLOBAL
        libavformat>=60.16 libavcodec>=60.31 libavutil>=58.29)
    target_link_libraries(owl-fileinfo PRIVATE PkgConfig::owl_libav)
    # The wrapper (ffmpeg/, private) and the readers that need FFmpeg.
    target_sources(owl-fileinfo PRIVATE
        ffmpeg/avinput.h
        ffmpeg/avinput.cpp
        video/videoprobe.cpp
    )
else()
    # Without FFmpeg the readers still link, and find nothing.
    target_sources(owl-fileinfo PRIVATE video/videonone.cpp)
    message(WARNING "owl::fileinfo: OWL_FFMPEG is OFF: the container, "
        "the streams, codecs, colour and HDR never show, as if no file had them")
endif()

if(OWL_TAGLIB)
    if(NOT TARGET TagLib::tag)
        find_package(taglib CONFIG REQUIRED GLOBAL)
    endif()
    target_link_libraries(owl-fileinfo PRIVATE TagLib::tag)
    # The wrapper (taglib/, private): a file's properties, for the tags.
    target_sources(owl-fileinfo PRIVATE
        taglib/properties.h
        taglib/properties.cpp
    )
else()
    message(WARNING "owl::fileinfo: OWL_TAGLIB is OFF: audio and MP4 "
        "tags, covers and lyrics never show, nor the tags an MP4 or a Matroska "
        "keeps, as if no file had them")
endif()

if(OWL_EXIV2)
    if(NOT TARGET Exiv2::exiv2lib)
        find_package(exiv2 CONFIG REQUIRED GLOBAL)
    endif()
    target_link_libraries(owl-fileinfo PRIVATE Exiv2::exiv2lib)
    # The wrapper (exiv2/, private): XMP inside a picture, or a packet.
    target_sources(owl-fileinfo PRIVATE
        exiv2/xmp.h
        exiv2/xmp.cpp
        exiv2/imageprobe.cpp
    )
else()
    target_sources(owl-fileinfo PRIVATE image/imagenone.cpp)
    message(WARNING "owl::fileinfo: OWL_EXIV2 is OFF: EXIF, IPTC and "
        "XMP (camera, GPS, rating, tags) never show, as if no file had them")
endif()
