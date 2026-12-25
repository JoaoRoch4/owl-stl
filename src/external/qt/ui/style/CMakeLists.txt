set(owl_style_include "${owl_ui_root}/include/owl/external/qt/style")
set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

set(owl_style_sources)
foreach(name IN ITEMS animations colors draw drawtext drawwindows icons lamp
        render stylesettings)
    list(APPEND owl_style_sources ${name}.cpp ${owl_style_include}/${name}.h)
endforeach()

qt_add_library(owl-qt-style STATIC)
add_library(owl::qt-style ALIAS owl-qt-style)
qt_add_qml_module(owl-qt-style
    URI Owl.Style
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../qml/Owl/Style"
    QML_FILES Theme.qml
    SOURCES ${owl_style_sources}
        ${owl_style_include}/staticvalues.h ${owl_style_include}/textvalues.h)
target_include_directories(owl-qt-style
    PUBLIC $<BUILD_INTERFACE:${owl_ui_root}/include>
    # The types' registration, which Qt writes, names the headers alone.
    PRIVATE ${owl_style_include})
target_link_libraries(owl-qt-style PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick
    PRIVATE Qt6::Svg)
