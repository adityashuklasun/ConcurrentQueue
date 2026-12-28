cmake_minimum_required(VERSION 3.14)
project(ConcurrentQueue VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TESTS "Build GoogleTest suite" ON)
option(ENABLE_TSAN "Build with ThreadSanitizer (-fsanitize=thread)" OFF)

find_package(Threads REQUIRED)

add_library(concurrent_queue INTERFACE)
target_include_directories(concurrent_queue INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(concurrent_queue INTERFACE Threads::Threads)

add_executable(queue_demo src/main.cpp)
target_link_libraries(queue_demo PRIVATE concurrent_queue)
target_compile_options(queue_demo PRIVATE -Wall -Wextra -Wpedantic)

if(ENABLE_TSAN)
    target_compile_options(queue_demo PRIVATE -g -fsanitize=thread)
    target_link_options(queue_demo PRIVATE -fsanitize=thread)
endif()

if(BUILD_TESTS)
    enable_testing()
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.14.0
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(queue_tests tests/test_queue.cpp)
    target_link_libraries(queue_tests PRIVATE concurrent_queue gtest_main)
    target_compile_options(queue_tests PRIVATE -Wall -Wextra -Wpedantic)

    if(ENABLE_TSAN)
        target_compile_options(queue_tests PRIVATE -g -fsanitize=thread)
        target_link_options(queue_tests PRIVATE -fsanitize=thread)
    endif()

    include(GoogleTest)
    gtest_discover_tests(queue_tests)
endif()
