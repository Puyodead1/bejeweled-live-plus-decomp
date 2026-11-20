add_executable(bj_runtime_tests
    golden.inc
    golden_cases.cpp
    instantiate.cpp
    main.cpp
    test.h
    unit_tests.cpp
)
target_link_libraries(bj_runtime_tests PRIVATE bj_runtime)
target_include_directories(bj_runtime_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_test(NAME bj_runtime_tests COMMAND bj_runtime_tests)
