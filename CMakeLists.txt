cmake_minimum_required(VERSION 3.16)

project(MiniTaskManager
    VERSION 1.0.0
    DESCRIPTION "A Linux process and resource monitor"
    LANGUAGES C CXX
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MTM_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(MTM_BUILD_TESTS "Build the test suite" ON)

if(MTM_ENABLE_SANITIZERS)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "MTM_ENABLE_SANITIZERS requires GCC or Clang")
    endif()
endif()

add_library(mtm_system STATIC
    src/system/procfs_reader.c
    src/system/procfs_info.c
    src/system/procfs_resources.c
)
target_include_directories(mtm_system PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_options(mtm_system PRIVATE -Wall -Wextra -Wpedantic)

add_library(mtm_core STATIC
    src/monitor/process_monitor.cpp
    src/monitor/resource_monitor.cpp
    src/monitor/monitor_thread.cpp
    src/process/process_manager.cpp
)
target_include_directories(mtm_core PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(mtm_core PUBLIC mtm_system)
target_compile_options(mtm_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(mini-task-manager src/main.cpp)
target_link_libraries(mini-task-manager PRIVATE mtm_core)
target_compile_options(mini-task-manager PRIVATE -Wall -Wextra -Wpedantic)

if(MTM_BUILD_TESTS)
    enable_testing()

    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2
        GIT_SHALLOW TRUE
    )
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(mtm-tests tests/test_process.cpp)
    target_link_libraries(mtm-tests PRIVATE mtm_core GTest::gtest_main)
    target_compile_options(mtm-tests PRIVATE -Wall -Wextra -Wpedantic)

    include(GoogleTest)
    gtest_discover_tests(mtm-tests)
endif()

install(TARGETS mini-task-manager RUNTIME DESTINATION bin)
