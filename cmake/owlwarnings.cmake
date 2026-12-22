# owl_warnings(<target>): the warnings of owl's own code, the same in every
# part and the same as vkl's (the user, 2026-12-22: "Usa o clang 23 com as
# flags"). With clang, a member touched without its lock (OWL_GUARDED_BY)
# stops the build; from clang 23 on, a reference that outlives what it points
# to (OWL_LIFETIMEBOUND) is followed along the whole function.
include_guard(GLOBAL)

function(owl_warnings target)
    set(all -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
        -Wold-style-cast -Wshadow -Wnon-virtual-dtor)
    set(locks -Wthread-safety -Werror=thread-safety)
    # Not the whole -Wlifetime-safety: its invalidation check takes a lambda
    # that captures a container by reference for a use of its elements.
    set(lifetimes -Wlifetime-safety-permissive)
    target_compile_options(${target} PRIVATE
        "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:${all}>"
        "$<$<CXX_COMPILER_ID:Clang,AppleClang>:${locks}>"
        "$<$<AND:$<CXX_COMPILER_ID:Clang>,$<VERSION_GREATER_EQUAL:$<CXX_COMPILER_VERSION>,23>>:${lifetimes}>")
endfunction()
