
ZZ_PROJECT(system_monitor)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(SYSTEM_MONITOR_ROOT  ${CMAKE_CURRENT_LIST_DIR})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(toolchain/aarch64)

option(SYSTEM_MONITOR_ENABLE_BPF "Enable libbpf-based signal monitor" ON)
set(SIGNAL_MONITOR_BPF_ENABLED FALSE)
if(SYSTEM_MONITOR_ENABLE_BPF)
    add_subdirectory(bpf)
endif()

if(SIGNAL_MONITOR_BPF_ENABLED)
    set(_SM_SIGNAL_MONITOR_DEF "ENABLE_COLLECT_SIGNAL_MONITOR_INFO=1")
else()
    set(_SM_SIGNAL_MONITOR_DEF "ENABLE_COLLECT_SIGNAL_MONITOR_INFO=0")
endif()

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
        $ENV{HOVER_REPO_ROOT}/src/drone_base/event_tracking/libets/include
        ${SIGNAL_MONITOR_BPF_INCLUDE_DIRS}
    LINK_LIBS
        log
        libhlog
        ets
    COMPONENT
        core
    PKG system_monitor
)

if(SIGNAL_MONITOR_BPF_ENABLED)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES aarch64)
        set(_SM_TARGET "system_monitor-system_monitor-Linux-64")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES arm)
        set(_SM_TARGET "system_monitor-system_monitor-Linux-32")
    else()
        set(_SM_TARGET "system_monitor-system_monitor-${CMAKE_SYSTEM_NAME}")
    endif()

    if(TARGET ${_SM_TARGET})
        target_compile_definitions(${_SM_TARGET} PRIVATE ${_SM_SIGNAL_MONITOR_DEF})
        add_dependencies(${_SM_TARGET} signal_monitor_skel_target)
        target_link_libraries(${_SM_TARGET} PRIVATE ${SIGNAL_MONITOR_BPF_LIBRARIES})
        if(SIGNAL_MONITOR_BPF_LINK_DIRS)
            target_link_directories(${_SM_TARGET} PRIVATE ${SIGNAL_MONITOR_BPF_LINK_DIRS})
        endif()
        if(SIGNAL_MONITOR_BPF_SYSTEM_LIBS)
            target_link_libraries(${_SM_TARGET} PRIVATE ${SIGNAL_MONITOR_BPF_SYSTEM_LIBS})
        endif()
    endif()
else()
    if(CMAKE_SYSTEM_PROCESSOR MATCHES aarch64)
        set(_SM_TARGET "system_monitor-system_monitor-Linux-64")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES arm)
        set(_SM_TARGET "system_monitor-system_monitor-Linux-32")
    else()
        set(_SM_TARGET "system_monitor-system_monitor-${CMAKE_SYSTEM_NAME}")
    endif()
    if(TARGET ${_SM_TARGET})
        target_compile_definitions(${_SM_TARGET} PRIVATE ${_SM_SIGNAL_MONITOR_DEF})
    endif()
endif()

if(TARGET ${_SM_TARGET})
    target_compile_options(${_SM_TARGET} PRIVATE -ggdb -O3 -fno-omit-frame-pointer -fno-optimize-sibling-calls)
    target_link_options(${_SM_TARGET} PRIVATE -rdynamic)
endif()
