cmake_minimum_required(VERSION 3.20)

project(market_data_aggregator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(market_data_core STATIC
    src/market_data_aggregator.cpp
)

target_include_directories(market_data_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(market_data_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(market_data_core PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_executable(market_data_demo
    src/main.cpp
)

target_link_libraries(market_data_demo
    PRIVATE market_data_core
)

include(CTest)

if(BUILD_TESTING)
    find_package(Threads REQUIRED)

    add_executable(market_data_tests
        tests/market_data_tests.cpp
    )

    target_link_libraries(market_data_tests
        PRIVATE market_data_core Threads::Threads
    )

    foreach(test_case IN ITEMS
        independent_winners winner_replacement instrument_isolation
        invalid_updates stale_updates tied_prices concurrent_updates
    )
        add_test(NAME ${test_case} COMMAND market_data_tests ${test_case})
    endforeach()
    set_tests_properties(concurrent_updates PROPERTIES TIMEOUT 30)
endif()
