add_executable(bejeweled main.cpp)
# The translated modules are OBJECT libraries: linking them adds their object files.
target_link_libraries(bejeweled PRIVATE bj_game bj_sexy bj_xna bj_bcl bj_runtime bj_sdl2 bj_options)
target_precompile_headers(bejeweled PRIVATE "<game/all.h>")
if(MSVC)
    target_compile_options(bejeweled PRIVATE /bigobj)
endif()

if(BJ_PLATFORM_SWITCH)
    nx_generate_nacp(bejeweled.nacp
        NAME "Bejeweled Live+"
        AUTHOR "BejeweledLive port"
        VERSION "${PROJECT_VERSION}")
    # The port's own icon (tools/make-icon.py draws it; the game's art must not be reused).
    set(bj_icon "${CMAKE_CURRENT_SOURCE_DIR}/icon.jpg")
    # The game data goes into the NRO's RomFS (romfs:/Content), staged from BJ_GAME_DATA without the .wma music.
    set(BJ_GAME_DATA "${PROJECT_SOURCE_DIR}/../GameData" CACHE PATH "Folder holding the game's Content folder")
    set(romfs "${CMAKE_CURRENT_BINARY_DIR}/romfs")
    file(GLOB_RECURSE content CONFIGURE_DEPENDS "${BJ_GAME_DATA}/Content/*")
    if(content)
        add_custom_command(
            OUTPUT "${romfs}.stamp"
            COMMAND "${CMAKE_COMMAND}" "-DSRC=${BJ_GAME_DATA}/Content" "-DDST=${romfs}/Content"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/StageRomfs.cmake"
            COMMAND "${CMAKE_COMMAND}" -E touch "${romfs}.stamp"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/StageRomfs.cmake" ${content}
            COMMENT "Staging the game data for RomFS"
            VERBATIM)
        add_custom_target(bejeweled_romfs DEPENDS "${romfs}.stamp")
        # The properties nx_create_nro reads from an asset target.
        set_target_properties(bejeweled_romfs PROPERTIES DKP_ASSET_FOLDER "${romfs}" DKP_ASSET_FILES "${romfs}.stamp")
        nx_create_nro(bejeweled NACP bejeweled.nacp ICON "${bj_icon}" ROMFS bejeweled_romfs)
    else()
        message(WARNING "No game data in ${BJ_GAME_DATA}/Content: the NRO reads it from sdmc:/switch/bejeweled/")
        nx_create_nro(bejeweled NACP bejeweled.nacp ICON "${bj_icon}")
    endif()
else()
    bj_copy_runtime_dlls(bejeweled)
endif()
