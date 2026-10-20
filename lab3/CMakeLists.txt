add_library(lab3_io STATIC src/matrix.c src/filters.c src/queue.c)
target_include_directories(lab3_io PUBLIC src/include)

add_executable(lab3 src/main.c)
target_link_libraries(lab3 PRIVATE lab3_io)
