ZZ_PROJECT(system_monitor)

set(SYSTEM_MONITOR_ROOT  ${CMAKE_CURRENT_LIST_DIR})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(toolchain/aarch64)

ZZ_MODULE(
    NAME system_monitor
    TYPE APP
    SOURCES
        ${SYSTEM_MONITOR_ROOT}/src
        ${SYSTEM_MONITOR_ROOT}/utils
        ${SYSTEM_MONITOR_ROOT}/main.cpp
    INCS
        ${SYSTEM_MONITOR_ROOT}/include
        ${SYSTEM_MONITOR_ROOT}/utils
    LINK_LIBS
        log
        libhlog
    COMPONENT
        core
    PKG system_monitor
)