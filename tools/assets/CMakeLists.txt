# owl-assets and owl-textures: owl::bake on the command line (OWL_ASSETS). How:
# README.md. Only the textures in a program of their own (the user, 2026-12-26:
# "Cria um executalvel separa pra quando for só comprimir as texturas").
foreach(tool IN ITEMS assets textures)
    add_executable(owl-${tool} ${tool}.cpp)
    target_link_libraries(owl-${tool} PRIVATE owl::bake)
    owl_warnings(owl-${tool})
endforeach()
