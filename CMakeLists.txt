cmake_minimum_required(VERSION 3.10)
project(syncbreak VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

add_executable(syncbreak syncbreak.cpp)
target_link_libraries(syncbreak Threads::Threads)

# 优化
target_compile_options(syncbreak PRIVATE -O3 -march=native)

# 安装
install(TARGETS syncbreak DESTINATION bin)
