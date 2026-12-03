cmake_minimum_required(VERSION 3.10)
project(lab4 C)

set(CMAKE_C_STANDARD 11)

find_package(Threads REQUIRED)

add_executable(child child.c shared.c)
add_executable(parent parent.c shared.c)

target_link_libraries(child Threads::Threads)
target_link_libraries(parent Threads::Threads)

add_dependencies(parent child)
