cmake_minimum_required(VERSION 3.16)
project(bulls_and_cows LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)
add_compile_definitions(_POSIX_C_SOURCE=200809L)
if(APPLE)
    add_compile_definitions(_DARWIN_C_SOURCE)
endif()

add_executable(server src/server.c src/game.c src/ipc.c)
add_executable(client src/client.c src/ipc.c)
