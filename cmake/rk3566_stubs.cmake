# Empty libinkview.so and libcurl.so.4 to link against, see rk3566.cmake. A function missing here fails the linking.
set(STUBS ${CMAKE_BINARY_DIR}/stubs)
set(INKVIEW_CALLS ClearScreen CloseApp CloseProgressbar Dialog Dialog3 DrawBitmap DrawLine DrawPanel DrawRect DrawTextRect
    FillArea FullUpdate GetDeviceModel GetSoftwareVersion InkViewMain InvertAreaBW NetConnect currentLang OpenBook OpenFont OpenProgressbar
    PanelHeight PartialUpdate QueryNetwork ScreenHeight ScreenWidth SetFont SetHardTimer SetPanelType StringWidth
    TextRectHeight UpdateProgressbar iv_get_default_font)
set(CURL_CALLS curl_easy_cleanup curl_easy_getinfo curl_easy_init curl_easy_perform curl_easy_setopt curl_easy_strerror
    curl_global_init curl_share_cleanup curl_share_init curl_share_setopt curl_slist_append curl_slist_free_all)
function(add_stub name calls)
    set(code "")
    foreach(call ${calls})
        string(APPEND code "void ${call}(void) {}\n")
    endforeach()
    file(WRITE ${STUBS}/${name}.c "${code}")
    add_library(${name} SHARED ${STUBS}/${name}.c)
    set_target_properties(${name} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${STUBS})
    target_compile_options(${name} PRIVATE -fno-builtin)
endfunction()
add_stub(inkview "${INKVIEW_CALLS}")
add_stub(curl "${CURL_CALLS}")
set_target_properties(curl PROPERTIES SOVERSION 4)
