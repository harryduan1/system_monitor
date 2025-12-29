cmake_minimum_required(VERSION 3.14)

project(system_monitor)

set(CMAKE_CXX_STANDARD 17)

file(GLOB_RECURSE SRC_FILES "src/*.c" "src/*.cpp")
file(GLOB_RECURSE UTILS_SRC_FILES "utils/*.c" "utils/*.cpp")

set(HLOG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/hlog)

include_directories(${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/utils ${HLOG_DIR}/include)

link_directories(
    ${HLOG_DIR}
)

add_executable(system_monitor main.cpp ${SRC_FILES} ${UTILS_SRC_FILES})

target_link_libraries(system_monitor pthread log hlog rt)