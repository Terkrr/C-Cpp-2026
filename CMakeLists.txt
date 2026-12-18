cmake_minimum_required(VERSION 3.21)
project(ccpp2026)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

add_executable(p01_running_letter level1/p01_running_letter/main.cpp)

add_executable(p02_is_prime  level1/p02_is_prime/main.cpp)

add_executable(p03_all_primes  level1/p03_all_primes/main.cpp)

add_executable(p04_hanoi  level1/p04_hanoi/main.cpp)

add_executable(p05_maze  level1/p05_maze/main.cpp)

add_executable(p06_push_boxes  level1/p06_push_boxes/main.cpp)

add_executable(p07_linked_list  level1/p07_linked_list/main.cpp)

add_executable(p08_warehouse  level1/p08_warehouse/main.cpp)

add_executable(p09_safe_array_cpp  level1/p09_safe_array_cpp/main.cpp)

add_executable(p10_zoo_cpp  level1/p10_zoo_cpp/main.cpp)

add_executable(GA  level2/GA/main.cpp)

add_executable(NeuralNetworks  level2/NeuralNetworks/main.cpp)

add_executable(PI  level2/PI/main.cpp)

add_executable(SkipList  level2/SkipList/main.cpp)

file(COPY
    level1/p06_push_boxes/map1.txt
    level1/p06_push_boxes/map2.txt
    level1/p06_push_boxes/map3.txt
    level2/GA/map.txt
    DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
)
