cmake_minimum_required(VERSION 3.13)
project(market CXX C)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MK_DEVICE "Build the PocketBook application (needs the PocketBook SDK)" OFF)
set(MK_PLATFORM "allwinner" CACHE STRING "Platform of the reader: allwinner or rk3566")
set(MK_VERSION "dev" CACHE STRING "Version shown in the application")

set(TP ${CMAKE_SOURCE_DIR}/third_party)
file(GLOB CORE_SOURCES ${CMAKE_SOURCE_DIR}/src/core/*.cpp)
add_library(core STATIC ${CORE_SOURCES} ${TP}/cjson/cJSON.c ${TP}/monocypher/monocypher.c
    ${TP}/monocypher/monocypher-ed25519.c ${TP}/miniz/miniz.c ${TP}/miniz/miniz_tinfl.c ${TP}/miniz/miniz_tdef.c
    ${TP}/miniz/miniz_zip.c)
target_include_directories(core PUBLIC src/core ${TP}/cjson)
target_include_directories(core PRIVATE ${TP}/monocypher ${TP}/miniz)
target_compile_options(core PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)

if(MK_DEVICE)
    include(cmake/device.cmake)
else()
    file(GLOB TEST_SOURCES ${CMAKE_SOURCE_DIR}/tests/*.cpp)
    add_executable(tests ${TEST_SOURCES})
    target_include_directories(tests PRIVATE ${TP}/miniz ${TP}/monocypher)
    target_link_libraries(tests PRIVATE core)
    add_executable(check_catalog tools/check_catalog.cpp)
    target_link_libraries(check_catalog PRIVATE core)
    enable_testing()
    add_test(NAME tests COMMAND tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()
