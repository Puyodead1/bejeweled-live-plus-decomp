# Copies the game's Content folder into the Switch RomFS staging folder: cmake -DSRC=<Content> -DDST=<romfs>/Content -P
# The .wma music is left out: the port plays the .wav files tools/convert-music.py makes next to them. file(COPY)
# keeps timestamps and skips files that are already up to date, so later builds only copy what changed. Files that
# were removed from SRC are removed from DST too.
if(NOT IS_DIRECTORY "${SRC}")
    message(FATAL_ERROR "StageRomfs: no game data at ${SRC}")
endif()

file(GLOB_RECURSE wma RELATIVE "${SRC}" "${SRC}/*.wma")
foreach(f IN LISTS wma)
    string(REGEX REPLACE "\\.wma$" ".wav" wav "${f}")
    if(NOT EXISTS "${SRC}/${wav}")
        message(FATAL_ERROR "StageRomfs: ${wav} is missing; run tools/convert-music.py first")
    endif()
endforeach()

file(MAKE_DIRECTORY "${DST}")
file(COPY "${SRC}/" DESTINATION "${DST}" PATTERN "*.wma" EXCLUDE)

file(GLOB_RECURSE staged RELATIVE "${DST}" "${DST}/*")
foreach(f IN LISTS staged)
    if(NOT EXISTS "${SRC}/${f}" OR f MATCHES "\\.wma$")
        file(REMOVE "${DST}/${f}")
    endif()
endforeach()
