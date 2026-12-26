# owl::model: a model in one file (.owl3), and the surface things land on. No
# Qt and no library (the user, 2026-12-26: "reescreve sem a biblioteca do Qt").
# The app takes it from source, as src/image, after src/external/vkl: the
# vertices are owl::pbr's.
cmake_minimum_required(VERSION 3.25)

get_filename_component(owl_model_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET owl::pbr-gl)
    set(owl_model_pbr owl::pbr-gl)
elseif(TARGET owl::pbr-vulkan)
    set(owl_model_pbr owl::pbr-vulkan)
else()
    message(FATAL_ERROR "owl::model needs owl::pbr: make src/external/vkl "
        "(OWL_GL, or OWL_VK with OWL_VKC) first")
endif()

add_library(owl-model STATIC model.cpp solid.cpp tree.cpp scene.cpp)
# A scene out of a .blend, where there is owl::blend.
if(TARGET owl::blend)
    target_sources(owl-model PRIVATE fromblend.cpp)
    target_link_libraries(owl-model PUBLIC owl::blend)
endif()
add_library(owl::model ALIAS owl-model)
set_target_properties(owl-model PROPERTIES EXPORT_NAME model)
target_compile_features(owl-model PUBLIC cxx_std_23)
target_include_directories(owl-model PUBLIC
    $<BUILD_INTERFACE:${owl_model_root}/include>)
target_link_libraries(owl-model PUBLIC ${owl_model_pbr} PRIVATE owl::owl)
target_compile_options(owl-model PRIVATE
    "$<$<AND:$<NOT:$<CONFIG:Debug>>,$<CXX_COMPILER_ID:Clang,AppleClang,GNU>>:-O3;-fno-function-sections;-fno-data-sections>")
include(${owl_model_root}/cmake/owlwarnings.cmake)
owl_warnings(owl-model)
