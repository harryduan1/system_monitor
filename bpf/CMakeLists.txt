
cmake_minimum_required(VERSION 3.16)

include(ExternalProject)

# 默认路径
if(NOT DEFINED LIBBPF_BOOTSTRAP_ROOT)
    if(DEFINED ENV{LIBBPF_BOOTSTRAP_ROOT})
        set(LIBBPF_BOOTSTRAP_ROOT $ENV{LIBBPF_BOOTSTRAP_ROOT})
    else()
        set(LIBBPF_BOOTSTRAP_ROOT
            "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/libbpf-bootstrap")
    endif()
endif()
get_filename_component(LIBBPF_BOOTSTRAP_ROOT "${LIBBPF_BOOTSTRAP_ROOT}" ABSOLUTE)

if(NOT EXISTS "${LIBBPF_BOOTSTRAP_ROOT}/libbpf/src/Makefile")
    message(WARNING "libbpf-bootstrap not found")
    return()
endif()

# aarch64 库目录
set(AARCH64_LIBELF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/aarch64-libelf")
get_filename_component(AARCH64_LIBELF_ROOT "${AARCH64_LIBELF_ROOT}" ABSOLUTE)

set(AARCH64_ZLIB_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/aarch64-zlib")
get_filename_component(AARCH64_ZLIB_ROOT "${AARCH64_ZLIB_ROOT}" ABSOLUTE)

# 构建 libbpf
set(LIBBPF_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/libbpf")
set(LIBBPF_INCLUDE_DIR "${LIBBPF_PREFIX}")
set(LIBBPF_LIBRARY "${LIBBPF_PREFIX}/libbpf.a")

set(_libbpf_extra_cflags "")
set(_libbpf_extra_ldflags "")

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64"
   AND EXISTS "${AARCH64_LIBELF_ROOT}/include/libelf.h")
    set(_libbpf_extra_cflags "-I${AARCH64_LIBELF_ROOT}/include")
    set(_libbpf_extra_ldflags "-L${AARCH64_LIBELF_ROOT}/lib")
endif()

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64"
   AND EXISTS "${AARCH64_ZLIB_ROOT}/include/zlib.h")
    string(APPEND _libbpf_extra_cflags " -I${AARCH64_ZLIB_ROOT}/include")
    string(APPEND _libbpf_extra_ldflags " -L${AARCH64_ZLIB_ROOT}/lib")
endif()

string(APPEND _libbpf_extra_cflags " -Wno-error -D_GNU_SOURCE -include linux/limits.h")

ExternalProject_Add(signal_monitor_libbpf
    PREFIX "${CMAKE_CURRENT_BINARY_DIR}/libbpf_ep"
    SOURCE_DIR "${LIBBPF_BOOTSTRAP_ROOT}/libbpf/src"
    CONFIGURE_COMMAND ""
    BUILD_COMMAND make
        CC=${CMAKE_C_COMPILER}
        EXTRA_CFLAGS=${_libbpf_extra_cflags}
        EXTRA_LDFLAGS=${_libbpf_extra_ldflags}
        BUILD_STATIC_ONLY=1
        OBJDIR=${LIBBPF_PREFIX}/obj
        DESTDIR=${LIBBPF_PREFIX}
        INCLUDEDIR=
        LIBDIR=
        UAPIDIR=
        install install_uapi_headers
    BUILD_IN_SOURCE TRUE
    INSTALL_COMMAND ""
    STEP_TARGETS build
    BUILD_BYPRODUCTS ${LIBBPF_LIBRARY}
)

# 构建 bpftool (bootstrap)
set(BPFTOOL_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/bpftool")
set(BPFOBJECT_BPFTOOL_EXE "${BPFTOOL_PREFIX}/bootstrap/bpftool")

ExternalProject_Add(signal_monitor_bpftool
    PREFIX "${CMAKE_CURRENT_BINARY_DIR}/bpftool_ep"
    SOURCE_DIR "${LIBBPF_BOOTSTRAP_ROOT}/bpftool/src"
    CONFIGURE_COMMAND ""
    BUILD_COMMAND make bootstrap OUTPUT=${BPFTOOL_PREFIX}/ EXTRA_CFLAGS=-Wno-error=discarded-qualifiers
    BUILD_IN_SOURCE TRUE
    INSTALL_COMMAND ""
    STEP_TARGETS build
    BUILD_BYPRODUCTS ${BPFOBJECT_BPFTOOL_EXE}
)

# vmlinux.h 选择
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64")
    set(_bpf_arch_dir "x86")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64")
    set(_bpf_arch_dir "aarch64")
else()
    set(_bpf_arch_dir "${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(BPFOBJECT_VMLINUX_H "${LIBBPF_BOOTSTRAP_ROOT}/vmlinux.h/include/${_bpf_arch_dir}/vmlinux.h")
if(NOT EXISTS ${BPFOBJECT_VMLINUX_H})
    unset(BPFOBJECT_VMLINUX_H)
endif()

# Find clang
find_program(BPFOBJECT_CLANG_EXE NAMES clang DOC "Path to clang executable")
if(NOT BPFOBJECT_CLANG_EXE)
    message(FATAL_ERROR "clang not found")
endif()

# Get BPF system includes
execute_process(
    COMMAND bash -c "${BPFOBJECT_CLANG_EXE} -v -E - < /dev/null 2>&1 |
        sed -n '/<...> search starts here:/,/End of search list./{ s| \\(/.*\\)|-idirafter \\1|p }'"
    OUTPUT_VARIABLE CLANG_SYSTEM_INCLUDES_output
    ERROR_VARIABLE CLANG_SYSTEM_INCLUDES_error
    RESULT_VARIABLE CLANG_SYSTEM_INCLUDES_result
    OUTPUT_STRIP_TRAILING_WHITESPACE)
if(${CLANG_SYSTEM_INCLUDES_result} EQUAL 0)
    separate_arguments(CLANG_SYSTEM_INCLUDES UNIX_COMMAND ${CLANG_SYSTEM_INCLUDES_output})
    message(STATUS "BPF system include flags: ${CLANG_SYSTEM_INCLUDES}")
else()
    message(FATAL_ERROR "Failed to determine BPF system includes: ${CLANG_SYSTEM_INCLUDES_error}")
endif()

# Get target arch
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64")
    set(ARCH x86)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64")
    set(ARCH arm64)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "ppc64le")
    set(ARCH powerpc)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "mips")
    set(ARCH mips)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "riscv64")
    set(ARCH riscv)
else()
    set(ARCH ${CMAKE_SYSTEM_PROCESSOR})
endif()
message(STATUS "BPF target arch: ${ARCH}")

# 生成 .bpf.o 和 .skel.h
set(BPF_C_FILE "${CMAKE_CURRENT_SOURCE_DIR}/signal_monitor.bpf.c")
set(BPF_H_FILE "${CMAKE_CURRENT_SOURCE_DIR}/signal_monitor.h")
set(BPF_O_FILE "${CMAKE_CURRENT_BINARY_DIR}/signal_monitor.bpf.o")
set(BPF_SKEL_FILE "${CMAKE_CURRENT_BINARY_DIR}/signal_monitor.skel.h")

# Build BPF object file
add_custom_command(OUTPUT ${BPF_O_FILE}
    COMMAND ${BPFOBJECT_CLANG_EXE} -g -O2 -target bpf -D__TARGET_ARCH_${ARCH}
            ${CLANG_SYSTEM_INCLUDES} -I${CMAKE_CURRENT_SOURCE_DIR}
            -I${LIBBPF_INCLUDE_DIR}
            -I${LIBBPF_BOOTSTRAP_ROOT}/vmlinux.h/include/${_bpf_arch_dir}
            -c ${BPF_C_FILE} -o ${BPF_O_FILE}
    COMMAND_EXPAND_LISTS
    VERBATIM
    DEPENDS ${BPF_C_FILE} ${BPF_H_FILE} ${BPFOBJECT_VMLINUX_H} signal_monitor_libbpf signal_monitor_bpftool
    COMMENT "[clang] Building BPF object: signal_monitor")

# Build BPF skeleton header
add_custom_command(OUTPUT ${BPF_SKEL_FILE}
    COMMAND bash -c "${BPFOBJECT_BPFTOOL_EXE} gen skeleton ${BPF_O_FILE} > ${BPF_SKEL_FILE}"
    VERBATIM
    DEPENDS ${BPF_O_FILE}
    COMMENT "[skel]  Building BPF skeleton: signal_monitor")

# 自定义目标来生成 skel
add_custom_target(signal_monitor_skel_target ALL
    DEPENDS ${BPF_SKEL_FILE})
add_dependencies(signal_monitor_skel_target signal_monitor_libbpf signal_monitor_bpftool)

# 导出变量
set(SIGNAL_MONITOR_BPF_ENABLED TRUE PARENT_SCOPE)
set(SIGNAL_MONITOR_BPF_INCLUDE_DIRS
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${LIBBPF_INCLUDE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}"
    PARENT_SCOPE)
set(SIGNAL_MONITOR_BPF_LIBRARIES "${LIBBPF_LIBRARY}" PARENT_SCOPE)
set(SIGNAL_MONITOR_BPF_SKEL_FILE "${BPF_SKEL_FILE}" PARENT_SCOPE)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64")
    set(_link_dirs "")
    if(EXISTS "${AARCH64_LIBELF_ROOT}/lib/libelf.so")
        list(APPEND _link_dirs "${AARCH64_LIBELF_ROOT}/lib")
    endif()
    if(EXISTS "${AARCH64_ZLIB_ROOT}/lib/libz.so")
        list(APPEND _link_dirs "${AARCH64_ZLIB_ROOT}/lib")
    endif()
    set(SIGNAL_MONITOR_BPF_LINK_DIRS "${_link_dirs}" PARENT_SCOPE)
    set(SIGNAL_MONITOR_BPF_SYSTEM_LIBS -lelf -lz PARENT_SCOPE)
else()
    set(SIGNAL_MONITOR_BPF_LINK_DIRS "" PARENT_SCOPE)
    set(SIGNAL_MONITOR_BPF_SYSTEM_LIBS -lelf -lz PARENT_SCOPE)
endif()
