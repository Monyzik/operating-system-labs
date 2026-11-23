add_library(lab5_impl1 SHARED impl1.c)
add_library(lab5_impl2 SHARED impl2.c)

target_link_libraries(lab5_impl1 PRIVATE m)
target_link_libraries(lab5_impl2 PRIVATE m)

add_executable(lab5_program1 main_static.c input.c)
target_link_libraries(lab5_program1 PRIVATE lab5_impl1)

add_executable(lab5_program2 main_dynamic.c input.c)
add_dependencies(lab5_program2 lab5_impl1 lab5_impl2)
