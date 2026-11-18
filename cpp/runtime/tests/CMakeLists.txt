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

if(BJ_PLATFORM_SWITCH)
    nx_generate_nacp(bj_runtime_tests.nacp
        NAME "BJ runtime tests"
        AUTHOR "BejeweledLive port"
        VERSION "${PROJECT_VERSION}")
    nx_create_nro(bj_runtime_tests NACP bj_runtime_tests.nacp)
else()
    enable_testing()
    add_test(NAME bj_runtime_tests COMMAND bj_runtime_tests)
endif()
