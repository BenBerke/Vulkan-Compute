cmake_minimum_required(VERSION 4.4)
project(Noita)

set(CMAKE_CXX_STANDARD 20)

add_executable(Noita src/main.cpp
)

find_package(Vulkan REQUIRED)
find_package(SDL3 CONFIG REQUIRED)