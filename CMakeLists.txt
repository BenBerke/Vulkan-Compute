cmake_minimum_required(VERSION 4.4)
project(Noita)

set(CMAKE_CXX_STANDARD 20)

find_package(Vulkan REQUIRED)
find_package(SDL3 REQUIRED)

add_executable(Noita src/main.cpp
        src/Renderer.cpp
        Headers/Renderer.hpp
)

target_link_libraries(Noita PRIVATE
        SDL3::SDL3
        Vulkan::Vulkan
)
