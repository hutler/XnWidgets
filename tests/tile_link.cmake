# Match archive members on MSVC, GNU ld and Apple ld. Executable sizes depend
# on the toolchain and runtime, so log them without enforcing a byte threshold.
foreach(app IN ITEMS XnBasic XnContentBrowser)
    file(STRINGS "${MAP_PREFIX}${app}.map" matches REGEX "tile_grid[.](cpp[.])?o(bj)?([^a-zA-Z0-9_]|$)" LIMIT_COUNT 1)
    if(app STREQUAL "XnBasic" AND matches)
        message(FATAL_ERROR "XnBasic pulled in the unused tile model: ${matches}")
    elseif(app STREQUAL "XnContentBrowser" AND NOT matches)
        message(FATAL_ERROR "Could not identify the tile model in XnContentBrowser's link map")
    endif()
endforeach()
file(SIZE "${BASIC}" basic_size)
file(SIZE "${BROWSER}" browser_size)
message(STATUS "XnBasic ${basic_size} bytes, XnContentBrowser ${browser_size} bytes")
