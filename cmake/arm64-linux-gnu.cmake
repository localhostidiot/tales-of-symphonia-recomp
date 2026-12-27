set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
set(CMAKE_ASM_COMPILER aarch64-linux-gnu-gcc)

# The cross compiler provides the ARM64 C and C++ runtime. This prefix provides
# the target SDL2 and OpenGL ES development headers and linker libraries.
set(PORT_ARM64_PREFIX "/usr" CACHE PATH "ARM64 SDL2 and OpenGL ES development prefix")
set(SDL2_INCLUDE_DIR "${PORT_ARM64_PREFIX}/include/SDL2" CACHE PATH "SDL2 headers")
set(SDL2_LIBRARY "${PORT_ARM64_PREFIX}/lib/aarch64-linux-gnu/libSDL2.so" CACHE FILEPATH "ARM64 SDL2")
set(STARLET_SDL2_INCLUDE_DIR "${SDL2_INCLUDE_DIR}" CACHE PATH "Starlet SDL2 headers")
set(STARLET_SDL2_LIBRARY "${SDL2_LIBRARY}" CACHE FILEPATH "Starlet ARM64 SDL2")
set(STARLET_GLES_INCLUDE_DIR "${PORT_ARM64_PREFIX}/include" CACHE PATH "OpenGL ES headers")
set(STARLET_GLES_LIBRARY "${PORT_ARM64_PREFIX}/lib/aarch64-linux-gnu/libGLESv2.so"
    CACHE FILEPATH "ARM64 OpenGL ES")
set(CMAKE_C_FLAGS_INIT "-isystem \"${PORT_ARM64_PREFIX}/include/aarch64-linux-gnu\"")
set(CMAKE_CXX_FLAGS_INIT "-isystem \"${PORT_ARM64_PREFIX}/include/aarch64-linux-gnu\"")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-Wl,--allow-shlib-undefined")
