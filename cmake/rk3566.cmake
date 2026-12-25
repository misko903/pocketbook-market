# Toolchain for the readers with RK3566 (hard-float): the cross compiler of Debian and Ubuntu, g++-arm-linux-gnueabihf.
# PocketBook publishes no SDK for them. The headers come from its SDK-B288 (-DPB_SDK=...): the market calls no function
# with a float or double, so the calls look the same. libinkview.so and libcurl.so.4 are linked as empty libraries with
# the names of the functions, made here; on the reader its own ones are loaded.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER arm-linux-gnueabihf-g++)
set(CMAKE_TRY_COMPILE_PLATFORM_VARIABLES PB_SDK)
set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-a55 -mfpu=neon-fp-armv8 -mfloat-abi=hard")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
# the reader may have an older libstdc++ than the compiler
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static-libstdc++ -static-libgcc -s")
set(MK_PLATFORM rk3566 CACHE STRING "Platform of the reader")
