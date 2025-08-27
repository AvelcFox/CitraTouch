cmake_minimum_required(VERSION 3.14)
project(r3ds_host CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(r3ds_remote
    src/remote_link.cpp
)
target_include_directories(r3ds_remote PUBLIC include)

add_executable(host_sim src/host_sim.cpp)
target_link_libraries(host_sim PRIVATE r3ds_remote)

if(UNIX AND NOT APPLE)
    target_link_libraries(r3ds_remote PRIVATE pthread)
endif()

if(WIN32)
    target_link_libraries(r3ds_remote PRIVATE ws2_32)
endif()

