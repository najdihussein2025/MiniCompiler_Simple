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

# The 3D narrated explainer of the Automata Lab (Qt Quick 3D in a QQuickWidget + Qt
# TextToSpeech). Without those modules the option switches itself off and the Automata Lab
# keeps its 2D drawing.
option(ENABLE_3D_EXPLAINER "Build the 3D narrated explainer of the Automata Lab" ON)

# Everything below needs Qt (optional: skipped if Qt 6 is not installed).
find_package(Qt6 COMPONENTS Core Widgets QUIET)
if(Qt6_FOUND AND Qt6_DIR MATCHES "[Aa]naconda")
    message(FATAL_ERROR "CMake found the Qt inside Anaconda (${Qt6_DIR}). Configure with "
                        "-DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64 (run.ps1 does this).")
endif()
if(Qt6_FOUND)
    message(STATUS "Using Qt ${Qt6_VERSION} from ${Qt6_DIR}")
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

    # The option says what you want; EXPLAINER_ACTIVE says what this Qt can build. Missing
    # modules switch it off for this configure only, so installing them later is enough.
    set(EXPLAINER_ACTIVE OFF)
    if(ENABLE_3D_EXPLAINER)
        find_package(Qt6 COMPONENTS Quick QuickWidgets Quick3D TextToSpeech QUIET)
        set(EXPLAINER_MISSING "")
        foreach(module Quick QuickWidgets Quick3D TextToSpeech)
            if(NOT Qt6${module}_FOUND)
                list(APPEND EXPLAINER_MISSING Qt6${module})
            endif()
        endforeach()
        if(EXPLAINER_MISSING)
            message(WARNING "3D explainer switched OFF: ${EXPLAINER_MISSING} not found next to ${Qt6_DIR}. "
                            "Install them with aqtinstall (modules qtquick3d qtshadertools qtspeech) "
                            "or configure with -DENABLE_3D_EXPLAINER=OFF. The Automata Lab keeps its 2D view.")
        else()
            set(EXPLAINER_ACTIVE ON)
        endif()
    endif()

    if(EXPLAINER_ACTIVE)
        message(STATUS "3D explainer: ON (Qt Quick 3D + TextToSpeech)")
        qt_policy(SET QTP0001 NEW)   # QML modules live under qrc:/qt/qml/
        file(GLOB EXPLAINER_SOURCES CONFIGURE_DEPENDS
            ${CMAKE_SOURCE_DIR}/src/explainer/*.cpp
            ${CMAKE_SOURCE_DIR}/src/explainer/*.h)
        file(GLOB EXPLAINER_QML RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
            ${CMAKE_SOURCE_DIR}/src/explainer/qml/*.qml)
        # Shaders of the custom arrow material, served next to the QML files.
        file(GLOB EXPLAINER_SHADERS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
            ${CMAKE_SOURCE_DIR}/src/explainer/qml/*.vert
            ${CMAKE_SOURCE_DIR}/src/explainer/qml/*.frag)
        foreach(qml_file ${EXPLAINER_QML} ${EXPLAINER_SHADERS})
            get_filename_component(qml_name ${qml_file} NAME)
            set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS ${qml_name})
        endforeach()
        set_source_files_properties(src/explainer/qml/Colors.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
        target_sources(CompilerStudio PRIVATE ${EXPLAINER_SOURCES})
        # The generated QML type registration includes the headers by bare name.
        target_include_directories(CompilerStudio PRIVATE ${CMAKE_SOURCE_DIR}/src/explainer)
        # Explainer3DView loads it with QQmlComponent(engine, "MiniCompiler.Explainer", "Scene").
        qt_add_qml_module(CompilerStudio
            URI MiniCompiler.Explainer
            VERSION 1.0
            QML_FILES ${EXPLAINER_QML}
            RESOURCES ${EXPLAINER_SHADERS})
        target_compile_definitions(CompilerStudio PRIVATE HAS_3D_EXPLAINER)
        # Network: the optional "Ask why" box (local Ollama). Multimedia: plays the WAV files of
        # the optional Piper voice (QtTextToSpeech already needs Multimedia).
        find_package(Qt6 COMPONENTS Network Multimedia REQUIRED)
        target_link_libraries(CompilerStudio PRIVATE
            Qt6::Quick Qt6::QuickWidgets Qt6::Quick3D Qt6::TextToSpeech Qt6::Network Qt6::Multimedia)
    else()
        message(STATUS "3D explainer: OFF (the Automata Lab uses its 2D view)")
    endif()
else()
    message(STATUS "Qt6 not found: building only the core library and core_tests "
                   "(the GUI, minicc and the runner need Qt 6).")
endif()
