# Builds for Windows on Linux, to check that it builds (and runs in Wine). MSYS2_ROOT: a folder MSYS2's ucrt64
# packages were unpacked into (it holds ucrt64/).
#   cmake -B build-win -G Ninja --toolchain cmake/mingw-cross.cmake -DMSYS2_ROOT=...
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES MSYS2_ROOT)
set(CMAKE_C_FLAGS_INIT "-mcrtdll=ucrt")
set(CMAKE_FIND_ROOT_PATH ${MSYS2_ROOT}/ucrt64)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(ENV{PKG_CONFIG_SYSROOT_DIR} ${MSYS2_ROOT})
set(ENV{PKG_CONFIG_LIBDIR} ${MSYS2_ROOT}/ucrt64/lib/pkgconfig)
set(PKG_CONFIG_EXECUTABLE /usr/bin/pkg-config)
