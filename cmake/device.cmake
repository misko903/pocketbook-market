# PocketBook build. Toolchain: SDK-B288/share/cmake/arm_conf.cmake after SDK-B288/bin/update_path.sh.
set(PB_SYSROOT ${CMAKE_FIND_ROOT_PATH})
add_executable(market src/ui/main.cpp src/ui/app.cpp src/ui/icons.cpp src/ui/embedded.cpp src/net/http.cpp)
target_include_directories(market PRIVATE src/net src/ui
    ${PB_SYSROOT}/usr/local/include ${PB_SYSROOT}/usr/include ${FREETYPE_INCLUDE_DIRS})
target_compile_definitions(market PRIVATE MK_VERSION="${MK_VERSION}" MK_PLATFORM="${MK_PLATFORM}"
    MK_ROOT="${CMAKE_SOURCE_DIR}")
target_link_directories(market PRIVATE ${PB_LINK_DIRECTORIES})
target_link_libraries(market PRIVATE core inkview curl pthread dl)
set_source_files_properties(src/ui/embedded.cpp PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/assets/cacert.pem;${CMAKE_SOURCE_DIR}/catalog/catalog.json;${CMAKE_SOURCE_DIR}/assets/icon.bmp;${CMAKE_SOURCE_DIR}/assets/icon_f.bmp")
