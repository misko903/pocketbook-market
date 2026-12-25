# PocketBook build. Toolchain: SDK-B288/share/cmake/arm_conf.cmake after SDK-B288/bin/update_path.sh.
# For the readers with RK3566: cmake/rk3566.cmake and -DPB_SDK=<SDK-B288>.
if(MK_PLATFORM STREQUAL "rk3566")
    include(cmake/rk3566_stubs.cmake)
    set(PB_SYSROOT ${STUBS})
    # only these headers; the rest of the sysroot belongs to another libc
    foreach(header inkview.h hwconfig.h)
        configure_file(${PB_SDK}/usr/arm-obreey-linux-gnueabi/sysroot/usr/local/include/${header}
            ${STUBS}/usr/local/include/${header} COPYONLY)
    endforeach()
    file(COPY ${PB_SDK}/usr/arm-obreey-linux-gnueabi/sysroot/usr/include/curl
        ${PB_SDK}/usr/arm-obreey-linux-gnueabi/sysroot/usr/include/zlib.h
        ${PB_SDK}/usr/arm-obreey-linux-gnueabi/sysroot/usr/include/zconf.h DESTINATION ${STUBS}/usr/include)
else()
    set(PB_SYSROOT ${CMAKE_FIND_ROOT_PATH})
endif()
set(CMAKE_SKIP_RPATH ON)  # no paths of this computer in the program
add_executable(market src/ui/main.cpp src/ui/app.cpp src/ui/icons.cpp src/ui/embedded.cpp src/net/http.cpp)
target_include_directories(market PRIVATE src/net src/ui
    ${PB_SYSROOT}/usr/local/include ${PB_SYSROOT}/usr/include ${FREETYPE_INCLUDE_DIRS})
target_compile_definitions(market PRIVATE MK_VERSION="${MK_VERSION}" MK_PLATFORM="${MK_PLATFORM}"
    MK_ROOT="${CMAKE_SOURCE_DIR}")
target_link_directories(market PRIVATE ${PB_LINK_DIRECTORIES})
target_link_libraries(market PRIVATE core inkview curl pthread dl)
set_source_files_properties(src/ui/embedded.cpp PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/assets/cacert.pem;${CMAKE_SOURCE_DIR}/catalog/catalog.json;${CMAKE_SOURCE_DIR}/assets/icon.bmp;${CMAKE_SOURCE_DIR}/assets/icon_f.bmp")
