cmake_minimum_required(VERSION 3.16)

project(ValleyViz VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

# Landscapes, methods and the race (Qt Core only), shared by the app and the tests
set(CORE_SOURCES
    landscape.cpp
    landscape.h
    race.cpp
    race.h
    algorithms/optimizer.cpp
    algorithms/optimizer.h
    algorithms/algorithmregistry.cpp
    algorithms/algorithmregistry.h
    algorithms/slopemethods.cpp
    algorithms/slopemethods.h
    algorithms/curvaturemethods.cpp
    algorithms/curvaturemethods.h
    algorithms/heightmethods.cpp
    algorithms/heightmethods.h
)

# The window, shared by the app and its test
set(WINDOW_SOURCES
    mainwindow.cpp
    mainwindow.h
    mapview.cpp
    mapview.h
    runview.cpp
    runview.h
    compareview.cpp
    compareview.h
    gameview.cpp
    gameview.h
    heightchart.cpp
    heightchart.h
    codeview.cpp
    codeview.h
    codedrawer.cpp
    codedrawer.h
    ${CORE_SOURCES}
    resources/resource.qrc
)

set(PROJECT_SOURCES main.cpp ${WINDOW_SOURCES})

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(ValleyViz MANUAL_FINALIZATION ${PROJECT_SOURCES})
else()
    add_executable(ValleyViz ${PROJECT_SOURCES})
endif()

target_include_directories(ValleyViz PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ValleyViz PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)

set_target_properties(ValleyViz PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(ValleyViz)
endif()

# --- Tests: cmake --build <dir> && ctest --test-dir <dir> --output-on-failure ---
option(VALLEYVIZ_BUILD_TESTS "Build the tests" ON)
if(VALLEYVIZ_BUILD_TESTS)
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    add_executable(tst_methods tests/tst_methods.cpp ${CORE_SOURCES})
    target_include_directories(tst_methods PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(tst_methods PRIVATE
        Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_methods COMMAND tst_methods)

    add_executable(tst_window tests/tst_window.cpp ${WINDOW_SOURCES})
    target_include_directories(tst_window PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(tst_window PRIVATE
        Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_window COMMAND tst_window)
    set_tests_properties(tst_window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
