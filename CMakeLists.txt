cmake_minimum_required(VERSION 3.16)

project(MiniCompilerStudio VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra)
endif()

# Core compiler library: pure C++, no Qt. Automata, lexer, parser, semantics, code generation.
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/src/core/*.cpp
    ${CMAKE_SOURCE_DIR}/src/core/*.h)
add_library(minicompiler_core STATIC ${CORE_SOURCES})
target_include_directories(minicompiler_core PUBLIC ${CMAKE_SOURCE_DIR}/src)

# Tests (plain asserts, no framework). Run with: ctest  or  ./core_tests
enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/*.cpp)
add_executable(core_tests ${TEST_SOURCES})
target_link_libraries(core_tests PRIVATE minicompiler_core)
target_compile_definitions(core_tests PRIVATE SAMPLES_DIR="${CMAKE_SOURCE_DIR}/tests/samples")
add_test(NAME core_tests COMMAND core_tests)

# Everything below needs Qt (optional: skipped if Qt 6 is not installed).
find_package(Qt6 COMPONENTS Core Widgets QUIET)
if(Qt6_FOUND)
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTORCC ON)

    # The runner: compiles and runs programs with the real g++, javac/java, dotnet and python
    # (QProcess, asynchronous). Used by the GUI, minicc and runner_tests; it has no widgets.
    file(GLOB RUNNER_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_SOURCE_DIR}/src/runner/*.cpp
        ${CMAKE_SOURCE_DIR}/src/runner/*.h)
    add_library(minicompiler_runner STATIC ${RUNNER_SOURCES})
    target_link_libraries(minicompiler_runner PUBLIC minicompiler_core Qt6::Core)

    # Command line: translate, run, translate + run + compare.
    add_executable(minicc ${CMAKE_SOURCE_DIR}/src/cli/main.cpp)
    target_link_libraries(minicc PRIVATE minicompiler_runner)

    # Runner tests: hello / compile error / runtime error / timeout / stdin / UTF-8 per language.
    # A language whose toolchain is not installed is skipped, not failed.
    add_executable(runner_tests ${CMAKE_SOURCE_DIR}/tests/runner/runner_tests.cpp)
    target_link_libraries(runner_tests PRIVATE minicompiler_runner)
    add_test(NAME runner_tests COMMAND runner_tests)

    file(GLOB_RECURSE GUI_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_SOURCE_DIR}/src/gui/*.cpp
        ${CMAKE_SOURCE_DIR}/src/gui/*.h
        ${CMAKE_SOURCE_DIR}/src/gui/*.qrc)
    add_executable(CompilerStudio WIN32 ${GUI_SOURCES})
    target_link_libraries(CompilerStudio PRIVATE minicompiler_runner Qt6::Widgets)
else()
    message(STATUS "Qt6 not found: building only the core library and core_tests "
                   "(the GUI, minicc and the runner need Qt 6).")
endif()
