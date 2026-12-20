# copy_directory merges. Refuse stale runtime files without deleting local content.
file(GLOB_RECURSE deployed LIST_DIRECTORIES false RELATIVE "${DEST}" "${DEST}/*")
foreach(relative IN LISTS deployed)
    if(NOT EXISTS "${SOURCE}/${relative}")
        message(FATAL_ERROR "Stale build asset: ${relative}. Preserve local files and configure a fresh build directory.")
    endif()
endforeach()
