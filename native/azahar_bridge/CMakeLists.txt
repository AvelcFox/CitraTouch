cmake_minimum_required(VERSION 3.14)
project(azahar_remote_lower CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(azahar_remote_lower
    src/az_remote_lower.cpp
)
target_include_directories(azahar_remote_lower PUBLIC include)
target_link_libraries(azahar_remote_lower PUBLIC r3ds_remote)

