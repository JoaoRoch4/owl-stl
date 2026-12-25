# Owl.Style and Owl.Controls: the OwlView's looks and its generic windows and
# controls, for every Qt Quick app of the user's (the player, the 3D demo, a
# terminal, an IDE): the user, 2026-12-25, "Já separa as janelas, todas as
# hierarquias do app como reutilizáveis", "Os genéricos do app você coloca na
# STL, para futuros apps como terminal e ide".
#
# - owl::qt-style, `import Owl.Style`: the palette and the themes (Colors,
#   Theme), the choices (StyleSettings), the kinds of windows, texts, shadows
#   and movements (Draw's tree, Animations). C++ in
#   include/owl/external/qt/style/, namespace owl::external::qt::style.
# - owl::qt-controls, `import Owl.Controls`: what draws them (GlassSurface,
#   AppDialog, TabWindow, InfoDialog, the buttons, tabs, menus, settings
#   rows). C++ in include/owl/external/qt/controls/.
#
# As owl::qt-core, never through vcpkg: moc and qmlcachegen must be the app's
# own Qt. An app takes this folder from source,
#   FetchContent_Declare(owlui ... SOURCE_SUBDIR src/external/qt/ui)
# and links owl::qt-controls and its plugins (owl_link_ui(<target>), below).
# Here, -DOWL_QT_UI=ON. A guide: README.md.
cmake_minimum_required(VERSION 3.21)

get_filename_component(owl_ui_root "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
file(STRINGS "${owl_ui_root}/CMakeLists.txt" owl_ui_project
    REGEX "^project\\(owl VERSION ")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" owl_ui_version
    "${owl_ui_project}")

# 6.9: SafeArea and RectangularShadow. Built and tried with 6.12.1.
find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Svg
    ShaderTools LinguistTools)
qt_policy(SET QTP0001 NEW)
if(QT_KNOWN_POLICY_QTP0005)
    # DEPENDENCIES TARGET <module>.
    qt_policy(SET QTP0005 NEW)
endif()

# Info gathers on a pool the watchdog counts.
if(NOT TARGET owl::owl)
    add_subdirectory(${owl_ui_root} ${CMAKE_CURRENT_BINARY_DIR}/owl)
endif()
if(NOT TARGET owl::qt-async)
    add_subdirectory(${owl_ui_root}/src/external/qt
        ${CMAKE_CURRENT_BINARY_DIR}/owl-qt)
endif()

set(CMAKE_AUTOMOC ON)
add_subdirectory(style)
add_subdirectory(controls)

foreach(owl_ui_target IN ITEMS owl-qt-style owl-qt-controls)
    set_target_properties(${owl_ui_target} PROPERTIES
        OWL_VERSION "${owl_ui_version}")
    target_compile_features(${owl_ui_target} PUBLIC cxx_std_23)
    if(COMMAND owl_speed)
        owl_speed(${owl_ui_target})
    endif()
    # No owl_warnings() here: they would cover the code Qt generates too.
endforeach()

# owl_link_ui(<target>): both modules in an executable or a library. Static
# QML modules: their plugins are linked too, or `import Owl.Controls` finds
# nothing.
function(owl_link_ui target)
    target_link_libraries(${target} PRIVATE
        owl::qt-controls owl-qt-controlsplugin owl-qt-styleplugin)
endfunction()
