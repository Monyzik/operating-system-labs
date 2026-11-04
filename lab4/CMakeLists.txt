add_library(lab4_mapping STATIC src/mapping.c
        src/include/mapping.h)

target_include_directories(lab4_mapping PUBLIC src/include)

target_compile_definitions(lab4_mapping PUBLIC _POSIX_C_SOURCE=200809L)

foreach (name parent child1 child2)
    add_executable(lab4_${name} src/${name}.c)
    target_link_libraries(lab4_${name} PRIVATE lab4_mapping)
endforeach ()

target_compile_definitions(lab4_parent PRIVATE
        CHILD1_PATH="$<TARGET_FILE:lab4_child1>"
        CHILD2_PATH="$<TARGET_FILE:lab4_child2>"
)

add_dependencies(lab4_parent lab4_child1 lab4_child2)