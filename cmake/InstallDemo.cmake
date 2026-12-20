# Only the course distribution contains this template. Preserve an existing
# account as a unit, even when a save or credential is under recovery.
set(profiles "${DEST}/save/profiles")
set(account "${profiles}/agent_demo")
if(EXISTS "${account}" OR IS_SYMLINK "${account}")
    return()
endif()

file(MAKE_DIRECTORY "${profiles}")
string(RANDOM LENGTH 16 nonce)
set(stage "${profiles}/.demo-${nonce}")
file(MAKE_DIRECTORY "${stage}")
foreach(name IN ITEMS credential.dat progress.dat.timelines)
    file(COPY_FILE "${TEMPLATE}/${name}" "${stage}/${name}")
endforeach()
file(RENAME "${stage}" "${account}" NO_REPLACE)
