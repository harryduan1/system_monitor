set(QRL_SDK_ROOT $ENV{QRL_SDK_ROOT})

#set(QRL_SDK_SYSROOT     ${QRL_SDK_ROOT}/toolchains/llvm/prebuilt/linux-x86_64/sysroot)
set(QRL_SDK_SYSROOT64   ${QRL_SDK_ROOT}/sysroot64)

set(ZEROZERO_SDK_ROOT   $ENV{ZEROZERO_SDK_ROOT})
set(ZEROZERO_SDK_INC    $ENV{ZEROZERO_SDK_INC})

set(AARCH64_CROSS_GCC_PREFIX aarch64-linux-gnu)
# Allows CMake to find headers in the architecture-specific include directories.
set(CMAKE_LIBRARY_ARCHITECTURE "${AARCH64_CROSS_GCC_PREFIX}")

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_VERSION 1)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(GCC_COMPILER_VERSION "9.x")

set(GCC_TARGET_PREFIX ${AARCH64_CROSS_GCC_PREFIX})

set(CMAKE_SYSROOT   "${QRL_SDK_SYSROOT64}")

set(CMAKE_C_COMPILER   ${GCC_TARGET_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${GCC_TARGET_PREFIX}-g++)
set(CMAKE_AS           ${GCC_TARGET_PREFIX}-as)
set(CMAKE_LD           ${GCC_TARGET_PREFIX}-ld)
set(CMAKE_STRIP        ${GCC_TARGET_PREFIX}-strip)
set(CMAKE_RANLIB       ${GCC_TARGET_PREFIX}-ranlib)
set(CMAKE_OBJCOPY      ${GCC_TARGET_PREFIX}-objcopy)
set(CMAKE_OBJDUMP      ${GCC_TARGET_PREFIX}-objdump)
set(CMAKE_AR           ${GCC_TARGET_PREFIX}-ar)
set(CMAKE_NM           ${GCC_TARGET_PREFIX}-nm)

set(C_CXX_FLAGS         "-fstack-protector-strong -pie -fPIE -Wa,--noexecstack -Wformat -Wformat-security -Werror=format-security -Wa,--noexecstack -fexpensive-optimizations -frename-registers -ftree-vectorize -finline-functions -finline-limit=64 -Wno-error=maybe-uninitialized -Wno-error=unused-result -Wl,-rpath-link=${QRL_SDK_SYSROOT64}/usr/lib")
set(CMAKE_C_FLAGS       "${C_CXX_FLAGS} -I${QRL_SDK_SYSROOT64}/usr/include -I${QRL_SDK_SYSROOT64}/usr/include/aarch64-linux-gnu")
set(CMAKE_CXX_FLAGS     "${C_CXX_FLAGS} -I${QRL_SDK_SYSROOT64}/usr/include -I${QRL_SDK_SYSROOT64}/usr/include/aarch64-linux-gnu")

set(LINKER_FLAGS        "-Wl,-z,relro,-z,now,-z,noexecstack -Wl,--hash-style=gnu -Wl,--as-needed")
#set(LINKER_FLAGS_EXE    "-Wl,--gc-sections")
if ("${ZEROZERO_SDK_ROOT}" STREQUAL "")
    set(CMAKE_SHARED_LINKER_FLAGS "${LINKER_FLAGS} ${CMAKE_SHARED_LINKER_FLAGS}")
    set(CMAKE_MODULE_LINKER_FLAGS "${LINKER_FLAGS} ${CMAKE_MODULE_LINKER_FLAGS}")
    set(CMAKE_EXE_LINKER_FLAGS    "${LINKER_FLAGS} ${LINKER_FLAGS_EXE} ${CMAKE_EXE_LINKER_FLAGS}")
else ()
    set(CMAKE_SHARED_LINKER_FLAGS "${LINKER_FLAGS} ${CMAKE_SHARED_LINKER_FLAGS} -L${ZEROZERO_SDK_ROOT}/lib64")
    set(CMAKE_MODULE_LINKER_FLAGS "${LINKER_FLAGS} ${CMAKE_MODULE_LINKER_FLAGS} -L${ZEROZERO_SDK_ROOT}/lib64")
    set(CMAKE_EXE_LINKER_FLAGS    "${LINKER_FLAGS} ${LINKER_FLAGS_EXE} ${CMAKE_EXE_LINKER_FLAGS} -L${ZEROZERO_SDK_ROOT}/lib64")
endif ()

if ("$ENV{BUILD_RELEASE_VERSION}" STREQUAL "TRUE")
    set(CMAKE_C_FLAGS   "${CMAKE_C_FLAGS}   -DRELEASE_VERSION")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DRELEASE_VERSION")
    set(CMAKE_C_FLAGS_RELEASE     "-O2 -DNDEBUG ${CMAKE_C_FLAGS_RELEASE}")
    set(CMAKE_CXX_FLAGS_RELEASE   "-O2 -DNDEBUG ${CMAKE_CXX_FLAGS_RELEASE}")
else()
    set(CMAKE_C_FLAGS_DEBUG       "-O0 ${CMAKE_C_FLAGS_DEBUG}")
    set(CMAKE_CXX_FLAGS_DEBUG     "-O0 ${CMAKE_CXX_FLAGS_DEBUG}")
endif ()


set(CMAKE_SKIP_RPATH TRUE CACHE BOOL "If set, runtime paths are not added when using shared libraries." )
if(NOT CMAKE_FIND_ROOT_PATH_MODE_LIBRARY)
  set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
endif()
                                                                                                                                                                          
if(NOT CMAKE_FIND_ROOT_PATH_MODE_INCLUDE)
  set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
endif()

if(NOT CMAKE_FIND_ROOT_PATH_MODE_PACKAGE)
  set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
endif()

# it will remove default "-rdynamic" added by CMake
set(CMAKE_SHARED_LIBRARY_LINK_C_FLAGS "")
set(CMAKE_SHARED_LIBRARY_LINK_CXX_FLAGS "")