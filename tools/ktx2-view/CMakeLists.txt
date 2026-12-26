# owl-ktx2-view: a KTX2 file in a window of Owl.Controls' (the user,
# 2026-12-26: "cria um executavel que mostra o ktx2 em uma janela qml", "Da stl
# mesmo"). OWL_KTX2_VIEW, off by default; it needs OWL_TEXTURE (the file's
# pixels) and OWL_QT_UI (the window).
if(NOT TARGET owl::texture OR NOT TARGET owl::qt-controls)
    message(FATAL_ERROR "OWL_KTX2_VIEW needs OWL_TEXTURE and OWL_QT_UI")
endif()
find_package(Qt6 6.9 REQUIRED COMPONENTS Quick QuickControls2 LinguistTools)

set(CMAKE_AUTOMOC ON)
qt_add_executable(owl-ktx2-view main.cpp)
qt_add_qml_module(owl-ktx2-view
    URI Owl.Ktx2View
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Owl/Ktx2View"
    # Where qmllint finds Owl.Style and Owl.Controls.
    IMPORT_PATH "${PROJECT_BINARY_DIR}/src/external/qt/ui/qml"
    QML_FILES Main.qml
    SOURCES ktx2view.cpp ktx2view.h
    DEPENDENCIES TARGET owl-qt-controls TARGET owl-qt-style)
qt_add_translations(owl-ktx2-view
    TS_FILES i18n/ktx2view_pt_BR.ts
    LUPDATE_OPTIONS -locations none -no-obsolete
    RESOURCE_PREFIX /i18n)
target_include_directories(owl-ktx2-view PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(owl-ktx2-view PRIVATE Qt6::Quick Qt6::QuickControls2
    owl::texture owl::owl)
target_compile_options(owl-ktx2-view PRIVATE -Wall -Wextra)
owl_link_ui(owl-ktx2-view)
