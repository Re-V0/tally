# Copyright (c) 2026 re-v0
# SPDX-License-Identifier: MPL-2.0

cmake_minimum_required(VERSION 3.21)
project(tally VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(TALLY_BUILD_APP "Build the program (needs ONNX Runtime)" ON)
option(TALLY_BUILD_TESTS "Build the tests" ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Sql Concurrent)

# --- the part without ONNX Runtime: sources, tags files, cache, guessing ---
add_library(tally_core STATIC
    src/core/Mover.cpp src/core/Mover.h
    src/core/Paths.cpp src/core/Paths.h
    src/core/Preprocess.cpp src/core/Preprocess.h
    src/core/Sidecar.cpp src/core/Sidecar.h
    src/core/Sources.cpp src/core/Sources.h
    src/core/TagFilter.cpp src/core/TagFilter.h
    src/core/TagModel.cpp src/core/TagModel.h
    src/core/TallyDb.cpp src/core/TallyDb.h
    src/core/Wd14Labels.cpp src/core/Wd14Labels.h
)
target_include_directories(tally_core PUBLIC src/core)
target_link_libraries(tally_core PUBLIC Qt6::Core Qt6::Gui Qt6::Sql)

if(TALLY_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Network LinguistTools)

    # ONNX Runtime: its CMake package where there is one, else the plain
    # header and library (Arch's onnxruntime-* packages, distribution builds).
    find_package(onnxruntime CONFIG QUIET)
    if(TARGET onnxruntime::onnxruntime)
        set(TALLY_ORT onnxruntime::onnxruntime)
    else()
        find_path(ORT_INCLUDE_DIR onnxruntime_cxx_api.h
                  PATH_SUFFIXES onnxruntime onnxruntime/core/session REQUIRED)
        find_library(ORT_LIBRARY onnxruntime REQUIRED)
        add_library(tally_ort INTERFACE)
        target_include_directories(tally_ort INTERFACE ${ORT_INCLUDE_DIR})
        target_link_libraries(tally_ort INTERFACE ${ORT_LIBRARY})
        set(TALLY_ORT tally_ort)
    endif()

    add_library(tally_engine STATIC
        src/core/ClipEncoder.cpp src/core/ClipEncoder.h
        src/core/Engine.cpp src/core/Engine.h
        src/core/Wd14Tagger.cpp src/core/Wd14Tagger.h
    )
    target_link_libraries(tally_engine PUBLIC tally_core Qt6::Concurrent PRIVATE ${TALLY_ORT})

    qt_add_executable(tally
        src/app/main.cpp
        src/app/Appearance.cpp src/app/Appearance.h
        src/app/Download.cpp src/app/Download.h
        src/app/MainWindow.cpp src/app/MainWindow.h
        src/app/ReviewModel.cpp src/app/ReviewModel.h
        src/app/SettingsDialog.cpp src/app/SettingsDialog.h
        data/tally.qrc
    )
    target_link_libraries(tally PRIVATE tally_engine Qt6::Widgets Qt6::Network)
    target_compile_definitions(tally PRIVATE TALLY_VERSION="${PROJECT_VERSION}")

    qt_add_translations(tally TS_FILES translations/tally_pl.ts translations/tally_de.ts
                        translations/tally_da.ts translations/tally_ru.ts LUPDATE_OPTIONS -no-obsolete
                        QM_FILES_OUTPUT_VARIABLE TALLY_QM)
    install(TARGETS tally RUNTIME DESTINATION bin)
    install(FILES ${TALLY_QM} DESTINATION share/tally/translations)
    install(FILES packaging/io.github.re_v0.Tally.desktop DESTINATION share/applications)
    install(FILES data/icons/hicolor/scalable/apps/io.github.re_v0.Tally.svg
            DESTINATION share/icons/hicolor/scalable/apps)
    install(FILES README.md NOTICE.md DESTINATION share/doc/tally)
    install(FILES LICENSES/MIT-OpenAI-CLIP.txt DESTINATION share/licenses/tally)
endif()

if(TALLY_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
    add_executable(test_core tests/test_core.cpp)
    target_link_libraries(test_core PRIVATE tally_core Qt6::Test)
    add_test(NAME core COMMAND test_core)
endif()
