set(owl_controls_include "${owl_ui_root}/include/owl/external/qt/controls")

set(owl_controls_sources)
foreach(name IN ITEMS clipboard cues haptics hittest info keyboard tabs)
    list(APPEND owl_controls_sources ${name}.cpp ${owl_controls_include}/${name}.h)
endforeach()
file(GLOB_RECURSE owl_controls_qml CONFIGURE_DEPENDS
    RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} *.qml)
file(GLOB owl_controls_icons CONFIGURE_DEPENDS
    RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} icons/*.svg)

qt_add_library(owl-qt-controls STATIC)
add_library(owl::qt-controls ALIAS owl-qt-controls)
# Each file imports Owl.Controls itself. Qt's other way, a qmldir in each
# folder that points at the module's resources, works only where those are at
# hand: an app's own qmllint and QML compiler saw no type of the library used
# inside another of its types.
qt_add_qml_module(owl-qt-controls
    URI Owl.Controls
    VERSION 1.0
    NO_GENERATE_EXTRA_QMLDIRS
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../qml/Owl/Controls"
    IMPORT_PATH "${CMAKE_CURRENT_BINARY_DIR}/../qml"
    QML_FILES ${owl_controls_qml}
    RESOURCES ${owl_controls_icons}
    SOURCES ${owl_controls_sources} ${owl_controls_include}/inforows.h
    DEPENDENCIES TARGET owl-qt-style)
target_include_directories(owl-qt-controls
    PUBLIC $<BUILD_INTERFACE:${owl_ui_root}/include>
    PRIVATE ${owl_controls_include})
target_link_libraries(owl-qt-controls
    PUBLIC owl::qt-style Qt6::QuickControls2
    PRIVATE owl::qt-async)

# The glass's blur (GlassSurface).
qt_add_shaders(owl-qt-controls "owl_glass_shaders"
    PREFIX "/qt/qml/Owl/Controls"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}"
    # Whole paths: Qt shows them to the IDE later, from the root's folder.
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/look/shaders/glassblurh.frag"
        "${CMAKE_CURRENT_SOURCE_DIR}/look/shaders/glassblurv.frag")

# The controls' own words. An app loads them beside its own:
#   translator.load(QLocale(), "owlui", "_", ":/i18n")
qt_add_translations(owl-qt-controls
    TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/i18n/owlui_pt_BR.ts
    LUPDATE_OPTIONS -locations none -no-obsolete
    RESOURCE_PREFIX /i18n)
