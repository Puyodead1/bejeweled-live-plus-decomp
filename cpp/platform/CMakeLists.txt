add_executable(bejeweled
    main.cpp
    screen.h
)
target_link_libraries(bejeweled PRIVATE bj_xna bj_sdl2 bj_options)

if(BJ_PLATFORM_SWITCH)
    nx_generate_nacp(bejeweled.nacp
        NAME "Bejeweled Live+"
        AUTHOR "BejeweledLive port"
        VERSION "${PROJECT_VERSION}")
    # The libnx default icon until the port has its own (it must not reuse the game's art).
    nx_create_nro(bejeweled NACP bejeweled.nacp)
else()
    bj_copy_runtime_dlls(bejeweled)
endif()
