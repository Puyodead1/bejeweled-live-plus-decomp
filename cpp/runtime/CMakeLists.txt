# C# runtime subset (namespace cs): object model, strings, collections, math, IO, time.
add_library(bj_runtime STATIC
    src/Core.cpp
    src/DateTime.cpp
    src/Format.cpp
    src/IO.cpp
    src/Math.cpp
    src/String.cpp
    src/Text.cpp
    src/Trace.cpp
)
target_include_directories(bj_runtime PUBLIC include)
target_link_libraries(bj_runtime PUBLIC bj_options)
if(NOT MSVC)
    # Float results must match the C# build bit for bit: no fused multiply-add.
    target_compile_options(bj_runtime PUBLIC -ffp-contract=off)
endif()

add_subdirectory(tests)
