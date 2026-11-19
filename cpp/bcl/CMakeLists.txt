# BCL types the translated code uses that cpp/runtime does not have (see tools/cs2cpp/provided.json). The headers
# are included by cpp/generated/stubs/stubs.h; the sources include it in turn.
add_library(bj_bcl STATIC
    include/bcl/Globalization.h
    include/bcl/Reflection.h
    include/bcl/Resources.h
    include/bcl/ResourceTables.h
    include/bcl/Collections.h
    include/bcl/IO.h
    include/bcl/System.h
    include/bcl/Threading.h
    src/Globalization.cpp
    src/IO.cpp
    src/Resources.cpp
    src/System.cpp
    src/Threading.cpp
)
if(EXISTS ${BJ_GENERATED_DIR}/tables/resources.cpp)
    target_sources(bj_bcl PRIVATE ${BJ_GENERATED_DIR}/tables/resources.cpp)
endif()
# ../xna/include: stubs.h includes the XNA headers (header-only from bj_bcl's side).
target_include_directories(bj_bcl PUBLIC include ${CMAKE_CURRENT_SOURCE_DIR}/../xna/include ${BJ_GENERATED_DIR})
target_link_libraries(bj_bcl PUBLIC bj_runtime PRIVATE bj_options)
if(MSVC)
    target_compile_options(bj_bcl PRIVATE /bigobj)
endif()
